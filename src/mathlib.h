#pragma once

#include <vector>

// The regression toolkit of keybr-math: polynomial.ts, sle.ts,
// linear-regression.ts, polynomial-regression.ts and model.ts. Evaluation
// order follows upstream so results agree to the last digits.

// `Polynomial`, with the coefficients lowest power first. The evaluation
// forms for degrees 0 to 3 are expanded, higher degrees use Horner's rule,
// as the Polynomial0..3 and PolynomialN classes do.
class Polynomial {
public:
    // `Polynomial.from`: trailing zero coefficients are dropped. Empty input
    // gives the constant zero, where upstream throws.
    static Polynomial from(const std::vector<double> &coef);

    const std::vector<double> &coef() const { return m_coef; }
    int degree() const { return static_cast<int>(m_coef.size()) - 1; }
    double eval(double x) const;
    Polynomial derivative() const;

private:
    explicit Polynomial(std::vector<double> coef) : m_coef(std::move(coef)) {}
    std::vector<double> m_coef;
};

// `Sle`: solves A * x = y by Gaussian elimination with partial pivoting.
// Upstream stores A column by column with y as the last column, and so does
// this, which keeps the pivoting order identical.
class Sle {
public:
    explicit Sle(int size);
    double &a(int row, int column) { return m_columns[static_cast<size_t>(column)][static_cast<size_t>(row)]; }
    double &y(int row) { return m_columns[static_cast<size_t>(m_size)][static_cast<size_t>(row)]; }
    std::vector<double> solve();

private:
    int m_size;
    std::vector<std::vector<double>> m_columns;
};

// `linearRegression` and `polynomialRegression`. The vectors must have the
// same, non-zero length (upstream throws, this throws std::invalid_argument).
Polynomial linearRegression(const std::vector<double> &vx, const std::vector<double> &vy);
Polynomial polynomialRegression(const std::vector<double> &vx, const std::vector<double> &vy, int degree);

// Coefficient of determination, `r2` in model.ts.
double r2(const std::vector<double> &vx, const std::vector<double> &vy, const Polynomial &model);

// `hasData` in util.ts.
inline bool hasData(size_t length) { return length >= 5; }
