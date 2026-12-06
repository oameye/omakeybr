#include "backend.h"

#include <QDateTime>

#include <algorithm>
#include <cmath>

#include "content.h"
#include "keyboard.h"
#include "keyboardoptions.h"
#include "keyemulator.h"
#include "lessons.h"
#include "resultio_ids.h"
#include "resultstore.h"
#include "settings.h"

namespace {

bool isDead(int key) { return key >= Qt::Key_Dead_Grave && key <= Qt::Key_Dead_Longsolidusoverlay; }

bool isModifier(int key) {
    return key == Qt::Key_Shift || key == Qt::Key_Alt || key == Qt::Key_AltGr || isDead(key);
}

} // namespace

Backend::Backend(Settings *settings, ResultStore *store, QObject *parent, std::optional<double> seed)
    : QObject(parent), m_settings(settings), m_store(store) {
    m_clock.start();
    m_clockBase = static_cast<double>(QDateTime::currentMSecsSinceEpoch());
    m_rng = std::make_unique<Lcg>(seed.value_or(m_clockBase));
    connect(m_settings, &Settings::changed, this, [this](const QString &key) {
        if (key.startsWith("lesson.") || key.startsWith("keyboard."))
            rebuild();
        else if (key.startsWith("textInput.stopOnError") || key.startsWith("textInput.forgiveErrors")
                 || key.startsWith("textInput.spaceSkipsWords"))
            rebuild();
    });
    connect(m_store, &ResultStore::writeFailed, this, [this](const QString &message) { setError(message); });
    if (!m_store->error().isEmpty())
        setError(m_store->error());
    rebuild();
}

Backend::~Backend() = default;

void Backend::reload() {
    // A damaged results file raised the error, and moving it aside clears it.
    setError(m_store->error());
    rebuild();
}

void Backend::rebuild() {
    m_inputSettings = m_settings->textInputSettings();
    const LessonSettings lessonSettings = m_settings->lessonSettings();

    // The keyboard the settings name, fitted together as upstream does.
    const KeyboardOptions options =
        KeyboardOptions::fromIds(m_settings->keyboardLanguage(), m_settings->keyboardLayout(),
                                 m_settings->text("keyboard.geometry"), m_settings->text("keyboard.zones"));
    m_emulator.reset();
    m_keyboard = std::make_unique<Keyboard>(options.keyboard());
    m_emulator = std::make_unique<KeyEmulator>(m_keyboard.get(), emulationFromInt(static_cast<int>(m_settings->emulation())));
    m_layoutId = options.layout().id;
    m_geometryId = options.geometry().id;
    m_zonesId = options.zones().id;
    const WeightedCodePointSet codePoints = m_keyboard->getCodePoints();
    m_codePoints.clear();
    QHash<CodePoint, int> weights;
    for (CodePoint c : codePoints.codePoints()) {
        m_codePoints.insert(c);
        weights.insert(c, codePoints.weight(c));
    }
    m_codePoints.insert(0x20);
    QString languageId = options.language().id;
    if (lessonSettings.type == LessonType::Books)
        if (const Book *book = findBook(lessonSettings.book))
            languageId = book->languageId;
    m_languageId = languageId;
    const Language language = Language::find(languageId).value_or(Language{languageId});
    auto model = PhoneticModel::load(language);
    if (!model) {
        setError(tr("The language model for %1 is missing from this build.").arg(languageId));
        m_lesson.reset();
        m_input = std::make_unique<TextInput>(QString(), m_inputSettings);
        emit textChanged();
        emit lessonChanged();
        return;
    }
    m_lesson = makeLesson(lessonSettings, model, loadWordList(language.id), m_codePoints);
    if (!m_lesson) {
        setError(tr("The book %1 is missing from this build.").arg(lessonSettings.book));
        m_input = std::make_unique<TextInput>(QString(), m_inputSettings);
        emit textChanged();
        emit lessonChanged();
        return;
    }

    m_lesson->setKeyWeights(weights);
    // Statistics start over from the stored results of this layout family,
    // as `Lesson.filter` and `Progress.seed` do.
    m_keyStats = KeyStatsMap(m_lesson->letters());
    m_results.clear();
    m_summaryAcc = MutableSummaryStats();
    m_dailyGoalAcc = std::make_unique<MutableDailyGoal>(lessonSettings.dailyGoal);
    m_topSpeed = m_topScore = 0;
    const QString family = layoutFamily(m_layoutId);
    for (const Result &r : m_store->results())
        if (layoutFamily(r.layout) == family && r.validate())
            appendResult(r, false);
    m_summary = m_summaryAcc.copy();
    m_dailyGoal = m_dailyGoalAcc->copy();
    m_lessonKeys = m_lesson->update(m_keyStats);
    emit statsChanged();
    emit lessonChanged();
    nextLesson();
}

double Backend::now() const { return m_clockBase + static_cast<double>(m_clock.nsecsElapsed()) / 1e6; }

void Backend::setError(const QString &error) {
    if (error == m_error)
        return;
    m_error = error;
    emit errorChanged();
}

QList<int> Backend::chars() const {
    // Packed as code point << 3 | attribute, so a keystroke repaints from
    // one small list rather than a list of maps.
    QList<int> out;
    if (m_input)
        for (const Char &c : m_input->chars())
            out << static_cast<int>(c.codePoint << 3 | static_cast<int>(c.attr));
    return out;
}

QVariantList Backend::lessonKeys() const {
    QVariantList out;
    for (const LessonKey &k : m_lessonKeys.keys()) {
        out << QVariantMap{{"label", k.letter.label},
                           {"codePoint", static_cast<int>(k.letter.codePoint)},
                           {"included", k.included},
                           {"focused", k.focused},
                           {"forced", k.forced},
                           {"confidence", k.confidence.value_or(-1)},
                           {"bestConfidence", k.bestConfidence.value_or(-1)},
                           {"speed", k.timeToType ? timeToSpeed(*k.timeToType) : 0.0},
                           {"bestSpeed", k.bestTimeToType ? timeToSpeed(*k.bestTimeToType) : 0.0}};
    }
    return out;
}

bool Backend::guided() const { return m_lesson && m_settings->lessonSettings().type == LessonType::Guided; }

QString Backend::focusedLetter() const {
    const LessonKey *k = m_lessonKeys.focused();
    return k ? k->letter.label : QString();
}

double Backend::focusedConfidence() const {
    const LessonKey *k = m_lessonKeys.focused();
    return k ? k->bestConfidence.value_or(0) : 1;
}

double Backend::focusedRemainingLessons() const {
    // keybr names the lessons left only when the fitted curve explains the
    // letter's progress well (certainty at least one half).
    const LessonKey *k = m_lessonKeys.focused();
    if (!k)
        return -1;
    const auto rate = LearningRate::from(m_keyStats.get(k->letter).samples(), Target{targetSpeed()});
    if (!rate || !(rate->certainty() >= 0.5) || !std::isfinite(rate->remainingLessons()))
        return -1;
    return rate->remainingLessons();
}

int Backend::includedCount() const { return static_cast<int>(m_lessonKeys.included().size()); }

double Backend::targetSpeed() const { return m_settings->lessonSettings().targetSpeed; }

double Backend::measureTimeToType(double timeStamp) {
    // `TimeToType` in keybr-textinput-events/lib/timetotype.ts: a character
    // that took modifier keys gets its time shared among those presses.
    const auto held = static_cast<double>(m_modifiersDown.size());
    m_modifiersDown.clear();
    const double duration = timeStamp - m_lastInput;
    m_lastInput = timeStamp;
    return duration / (held + 1);
}

int Backend::nextCodePoint() const {
    if (!m_input || m_input->completed())
        return 0;
    return static_cast<int>(m_input->text().toUcs4().value(m_input->pos()));
}

bool Backend::keyPressed(int key, const QString &text, int modifiers, int nativeScanCode) {
    if (!m_lesson)
        return false;
    // The physical key, for the virtual keyboard, and the character the
    // layout emulation makes of it (keybr-textinput-events/lib/emulation.ts).
    std::optional<CodePoint> typed;
    if (nativeScanCode > 0 && m_emulator) {
        const KeyEmulator::Result r = m_emulator->process(static_cast<unsigned>(nativeScanCode),
                                                          Qt::KeyboardModifiers(modifiers), text);
        if (!r.code.isEmpty() && !m_depressed.contains(r.code)) {
            m_depressed << r.code;
            emit depressedKeysChanged();
        }
        typed = r.codePoint;
    } else if (const QList<uint> ucs4 = text.toUcs4(); ucs4.size() == 1) {
        typed = ucs4.first();
    }
    if (isModifier(key)) {
        m_modifiersDown.insert(key, now());
        return false;
    }
    if (modifiers & (Qt::ControlModifier | Qt::MetaModifier)) {
        if (key == Qt::Key_Backspace && (modifiers & Qt::ControlModifier)) {
            m_input->clearWord();
            emit textChanged();
            return true;
        }
        return false;
    }
    if (key == Qt::Key_Backspace) {
        m_input->clearChar();
        emit textChanged();
        return true;
    }
    if (key == Qt::Key_Return || key == Qt::Key_Enter) {
        input(now(), 0x20);
        return true;
    }
    if (!typed || *typed < 0x20 || *typed == 0x7f)
        return false;
    input(now(), *typed);
    return true;
}

void Backend::releaseAllKeys() {
    m_modifiersDown.clear();
    if (!m_depressed.isEmpty()) {
        m_depressed.clear();
        emit depressedKeysChanged();
    }
}

void Backend::keyReleased(int key, int nativeScanCode) {
    if (nativeScanCode > 0 && m_emulator) {
        const QString code = m_emulator->process(static_cast<unsigned>(nativeScanCode), Qt::NoModifier, QString()).code;
        if (m_depressed.removeAll(code) > 0)
            emit depressedKeysChanged();
    }
    const auto it = m_modifiersDown.constFind(key);
    if (it == m_modifiersDown.constEnd())
        return;
    if (isDead(key))
        m_lastInput = it.value();
    m_modifiersDown.remove(key);
}

void Backend::input(double timeStamp, CodePoint codePoint) {
    const double timeToType = measureTimeToType(timeStamp);
    const Feedback result = m_input->appendChar(timeStamp, codePoint, timeToType);
    emit feedback(static_cast<int>(result));
    emit textChanged();
    if (m_input->completed())
        finishLesson(timeStamp);
}

void Backend::typeForTest(const QString &text, double interval) {
    double t = now();
    for (uint c : text.toUcs4()) {
        t += interval;
        input(t, c);
    }
}

void Backend::finishLesson(double timeStamp) {
    const Result result = Result::fromStats(m_settings->keyboardLayout(), m_lesson->textType(), std::floor(timeStamp),
                                            makeStats(m_input->steps()));
    if (result.validate()) {
        m_store->append(result);
        appendResult(result, true);
        m_summary = m_summaryAcc.copy();
        m_dailyGoal = m_dailyGoalAcc->copy();
        emit statsChanged();
        emit lessonChanged();
    }
    nextLesson();
}

void Backend::appendResult(const Result &result, bool announce) {
    // The events of page-practice/lib/practice/state: a new letter, a top
    // speed or score after the third lesson, and the daily goal reached.
    QSet<CodePoint> before;
    if (announce)
        for (const LessonKey &k : m_lessonKeys.included())
            before.insert(k.letter.codePoint);
    const double goalBefore = m_dailyGoalAcc->copy().value;

    m_results.push_back(result);
    m_keyStats.append(result);
    m_summaryAcc.append(result);
    m_dailyGoalAcc->append(result);

    const int count = static_cast<int>(m_results.size());
    if (result.speed() > m_topSpeed) {
        if (announce && count >= 3)
            emit topSpeed(result.speed(), m_topSpeed);
        m_topSpeed = result.speed();
    }
    if (result.score() > m_topScore) {
        if (announce && count >= 3)
            emit topScore(result.score(), m_topScore);
        m_topScore = result.score();
    }
    if (!announce)
        return;
    m_lessonKeys = m_lesson->update(m_keyStats);
    for (const LessonKey &k : m_lessonKeys.included())
        if (!before.contains(k.letter.codePoint))
            emit newLetter(k.letter.label);
    if (goalBefore < 1 && m_dailyGoalAcc->copy().value >= 1)
        emit dailyGoalReached();
}

void Backend::resetLesson() {
    if (!m_lesson)
        return;
    m_input->reset();
    emit textChanged();
}

void Backend::skipLesson() {
    if (m_lesson)
        nextLesson();
}

void Backend::nextLesson() {
    m_input = std::make_unique<TextInput>(m_lesson->generate(m_lessonKeys, *m_rng), m_inputSettings);
    m_modifiersDown.clear();
    emit textChanged();
}
