#include "mathlib.h"

#include <cmath>
#include <stdexcept>
#include <utility>

namespace {

void checkSameLength(const std::vector<double> &vx, const std::vector<double> &vy) {
    if (vx.size() != vy.size() || vx.empty())
        throw std::invalid_argument("regression needs equally long, non-empty vectors");
}

} // namespace

Polynomial Polynomial::from(const std::vector<double> &coef) {
    size_t n = coef.size();
    while (n > 1 && coef[n - 1] == 0)
        --n;
    if (n == 0)
        return Polynomial({0});
    return Polynomial(std::vector<double>(coef.begin(), coef.begin() + static_cast<std::ptrdiff_t>(n)));
}

double Polynomial::eval(double x) const {
    const std::vector<double> &c = m_coef;
    switch (c.size()) {
    case 1:
        return c[0];
    case 2:
        return c[0] + c[1] * x;
    case 3:
        return c[0] + c[1] * x + c[2] * x * x;
    case 4:
        return c[0] + c[1] * x + c[2] * x * x + c[3] * x * x * x;
    default: {
        double y = 0;
        for (size_t i = c.size() - 1; i > 0; --i)
            y = (y + c[i]) * x;
        return y + c[0];
    }
    }
}

Polynomial Polynomial::derivative() const {
    const std::vector<double> &c = m_coef;
    if (c.size() == 1)
        return Polynomial({0});
    // Polynomial1 to 3 scale by the literal integers 2 and 3, PolynomialN by
    // the index; the products are the same doubles either way.
    std::vector<double> d(c.size() - 1);
    for (size_t i = 1; i < c.size(); ++i)
        d[i - 1] = c[i] * static_cast<double>(i);
    return c.size() <= 4 ? Polynomial(std::move(d)) : from(d);
}

Sle::Sle(int size) : m_size(size), m_columns(static_cast<size_t>(size) + 1, std::vector<double>(static_cast<size_t>(size), 0.0)) {}

std::vector<double> Sle::solve() {
    const int size = m_size;
    auto A = [&](int column, int row) -> double & {
        return m_columns[static_cast<size_t>(column)][static_cast<size_t>(row)];
    };
    // A[i][j] in upstream is column i, row j.
    for (int i = 0; i < size; ++i) {
        int maxrow = i;
        for (int j = i + 1; j < size; ++j)
            if (std::abs(A(i, j)) > std::abs(A(i, maxrow)))
                maxrow = j;
        for (int k = i; k < size + 1; ++k)
            std::swap(A(k, i), A(k, maxrow));
        for (int j = i + 1; j < size; ++j)
            for (int k = size; k >= i; --k)
                A(k, j) -= (A(k, i) * A(i, j)) / A(i, i);
    }
    std::vector<double> x(static_cast<size_t>(size));
    for (int j = size - 1; j >= 0; --j) {
        double s = 0;
        for (int k = j + 1; k < size; ++k)
            s += A(k, j) * x[static_cast<size_t>(k)];
        x[static_cast<size_t>(j)] = (A(size, j) - s) / A(j, j);
    }
    return x;
}

Polynomial linearRegression(const std::vector<double> &vx, const std::vector<double> &vy) {
    checkSameLength(vx, vy);
    const size_t length = vx.size();
    double sx = 0;
    double sy = 0;
    for (size_t i = 0; i < length; ++i) {
        sx = sx + vx[i];
        sy = sy + vy[i];
    }
    const double mx = sx / static_cast<double>(length);
    const double my = sy / static_cast<double>(length);
    double s1 = 0;
    double s2 = 0;
    for (size_t i = 0; i < length; ++i) {
        const double t0 = vx[i] - mx;
        const double t1 = vy[i] - my;
        s1 = s1 + t0 * t1;
        s2 = s2 + t0 * t0;
    }
    const double a = my - (s1 / s2) * mx;
    const double b = s1 / s2;
    return Polynomial::from({a, b});
}

Polynomial polynomialRegression(const std::vector<double> &vx, const std::vector<double> &vy, int degree) {
    if (degree == 1)
        return linearRegression(vx, vy);
    checkSameLength(vx, vy);
    const size_t length = vx.size();
    const int size = degree + 1;
    Sle sle(size);
    for (int i = 0; i < size; ++i) {
        for (int j = 0; j < size; ++j) {
            double t = 0;
            for (size_t l = 0; l < length; ++l)
                t += std::pow(vx[l], i + j);
            sle.a(i, j) = t;
        }
    }
    for (int i = 0; i < size; ++i) {
        double t = 0;
        for (size_t l = 0; l < length; ++l)
            t += std::pow(vx[l], i) * vy[l];
        sle.y(i) = t;
    }
    return Polynomial::from(sle.solve());
}

double r2(const std::vector<double> &vx, const std::vector<double> &vy, const Polynomial &model) {
    checkSameLength(vx, vy);
    const size_t length = vx.size();
    double sy = 0;
    for (size_t i = 0; i < length; ++i)
        sy = sy + vy[i];
    const double my = sy / static_cast<double>(length);
    double ssres = 0;
    double sstot = 0;
    for (size_t i = 0; i < length; ++i) {
        const double t0 = vy[i] - model.eval(vx[i]);
        const double t1 = vy[i] - my;
        ssres = ssres + t0 * t0;
        sstot = sstot + t1 * t1;
    }
    return 1 - ssres / sstot;
}
