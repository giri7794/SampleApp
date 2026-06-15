/**
 * @file test_euparser.cpp
 * @brief Unit tests for the EU expression parser (EuExprParser.h).
 *
 * Covers:
 *   - Identity expression "x" → voltage pass-through
 *   - Empty expression → voltage unchanged
 *   - Scale: "x * 40"
 *   - Offset: "x + 1.0"
 *   - Combined: "(x - 0.5) * 100"
 *   - Division: "x / 2.5"
 *   - Division by zero → voltage returned unchanged
 *   - Invalid expression → voltage returned unchanged
 *   - 12-bit masking: bits above bit 11 are ignored
 *   - Boundary raw values: 0 and 4095
 *   - Case-insensitive 'X'
 *   - Negative result expression
 */

#include <QtTest>
#include <QString>
#include <cmath>

#include "common/EuExprParser.h"

static constexpr double TOL = 1e-9; /* comparison tolerance */

class TestEuParser : public QObject
{
    Q_OBJECT

private slots:

    /* ---------------------------------------------------------------- */
    /* evalEuExpression                                                  */
    /* ---------------------------------------------------------------- */

    void eval_emptyExpr_returnsX()
    {
        const double result = evalEuExpression(QString(), 1.23);
        QVERIFY(std::abs(result - 1.23) < TOL);
    }

    void eval_identityX_returnsX()
    {
        const double result = evalEuExpression(QLatin1String("x"), 1.5);
        QVERIFY(std::abs(result - 1.5) < TOL);
    }

    void eval_identityX_uppercase()
    {
        const double result = evalEuExpression(QLatin1String("X"), 0.75);
        QVERIFY(std::abs(result - 0.75) < TOL);
    }

    void eval_scale()
    {
        /* x * 40: voltage 2.5 → 100.0 */
        const double result = evalEuExpression(QLatin1String("x * 40"), 2.5);
        QVERIFY(std::abs(result - 100.0) < TOL);
    }

    void eval_offset()
    {
        /* x + 1.0: voltage 0.0 → 1.0 */
        const double result = evalEuExpression(QLatin1String("x + 1.0"), 0.0);
        QVERIFY(std::abs(result - 1.0) < TOL);
    }

    void eval_subtraction()
    {
        /* 5.0 - x: x=2.0 → 3.0 */
        const double result = evalEuExpression(QLatin1String("5.0 - x"), 2.0);
        QVERIFY(std::abs(result - 3.0) < TOL);
    }

    void eval_combined_parens()
    {
        /* (x - 0.5) * 100: x=1.0 → 50.0 */
        const double result = evalEuExpression(QLatin1String("(x - 0.5) * 100"), 1.0);
        QVERIFY(std::abs(result - 50.0) < TOL);
    }

    void eval_division()
    {
        /* x / 2.5: x=2.5 → 1.0 */
        const double result = evalEuExpression(QLatin1String("x / 2.5"), 2.5);
        QVERIFY(std::abs(result - 1.0) < TOL);
    }

    void eval_nestedParens()
    {
        /* ((x + 1.0) * 2.0) - 1.0: x=0.0 → 1.0 */
        const double result = evalEuExpression(QLatin1String("((x + 1.0) * 2.0) - 1.0"), 0.0);
        QVERIFY(std::abs(result - 1.0) < TOL);
    }

    void eval_divisionByZero_returnsX()
    {
        const double x = 1.234;
        const double result = evalEuExpression(QLatin1String("x / 0"), x);
        QVERIFY(std::abs(result - x) < TOL);
    }

    void eval_divisionByZeroLiteral_returnsX()
    {
        const double x = 0.5;
        const double result = evalEuExpression(QLatin1String("x / 0.0"), x);
        QVERIFY(std::abs(result - x) < TOL);
    }

    void eval_invalidExpression_returnsX()
    {
        /* Garbage expression — parser fails, returns x. */
        const double x = 2.0;
        const double result = evalEuExpression(QLatin1String("abc##"), x);
        QVERIFY(std::abs(result - x) < TOL);
    }

    void eval_negativeResult()
    {
        /* -x: x=1.5 → -1.5 */
        const double result = evalEuExpression(QLatin1String("-x"), 1.5);
        QVERIFY(std::abs(result - (-1.5)) < TOL);
    }

    void eval_leadingWhitespace()
    {
        const double result = evalEuExpression(QLatin1String("  x * 2"), 1.0);
        QVERIFY(std::abs(result - 2.0) < TOL);
    }

    /* ---------------------------------------------------------------- */
    /* adcToEu — ADC raw-to-EU pipeline                                 */
    /* ---------------------------------------------------------------- */

    void adcToEu_rawZero_expressionX_returnsZero()
    {
        /* raw=0 → voltage=0.0 → EU=0.0 */
        const double result = adcToEu(0U, QLatin1String("x"));
        QVERIFY(std::abs(result) < TOL);
    }

    void adcToEu_rawFull12bit_expressionX_returnsRefVoltage()
    {
        /* raw=0x0FFF (4095) → voltage = 4095 × 2.5 / 4095 = 2.5 */
        const double result = adcToEu(0x0FFFU, QLatin1String("x"));
        QVERIFY(std::abs(result - 2.5) < TOL);
    }

    void adcToEu_12bitMask_bitsAbove11_ignored()
    {
        /* raw=0xFFFF → raw & 0x0FFF = 0x0FFF = 4095 → same result as 0x0FFF */
        const double r1 = adcToEu(0xFFFFU, QLatin1String("x"));
        const double r2 = adcToEu(0x0FFFU, QLatin1String("x"));
        QVERIFY(std::abs(r1 - r2) < TOL);
    }

    void adcToEu_scale40_rawFull_returns100()
    {
        /* raw=4095 → voltage=2.5, "x * 40" → 100.0 */
        const double result = adcToEu(4095U, QLatin1String("x * 40"));
        QVERIFY(std::abs(result - 100.0) < TOL);
    }

    void adcToEu_emptyExpr_returnsVoltage()
    {
        /* empty expression → returns voltage directly */
        const double result = adcToEu(4095U, QString());
        QVERIFY(std::abs(result - 2.5) < TOL);
    }

    void adcToEu_divByZero_returnsVoltage()
    {
        /* Division by zero → falls back to voltage */
        const double voltage = static_cast<double>(2048U) * 2.5 / 4095.0;
        const double result  = adcToEu(2048U, QLatin1String("x / 0"));
        QVERIFY(std::abs(result - voltage) < TOL);
    }
};

QTEST_GUILESS_MAIN(TestEuParser)
#include "test_euparser.moc"
