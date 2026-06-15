/**
 * @file EuExprParser.h
 * @brief Engineering-unit expression parser shared across all UI modules.
 *
 * Provides a recursive-descent parser for simple arithmetic expressions
 * with a single variable 'x' representing the voltage derived from a
 * 12-bit ADC raw count.  The parser is intentionally small and dependency-free
 * so it can be included in both UI translation units and unit-test binaries.
 *
 * Grammar:
 *   expr   = term   (('+' | '-') term)*
 *   term   = factor (('*' | '/') factor)*
 *   factor = '-' factor | '(' expr ')' | NUMBER | 'x' | 'X'
 *
 * On any parse error or division by zero the functions return the voltage
 * unchanged so the UI never displays a nonsensical value.
 */

#ifndef DP_COMMON_EUEXPRPARSER_H
#define DP_COMMON_EUEXPRPARSER_H

#include "common/Types.h"

#include <QString>
#include <cstdlib>

/** @brief Recursive-descent parser for EU arithmetic expressions. */
struct EuParser {
    const char *pos;
    double      xVal;
    bool        ok;

    explicit EuParser(const char *str, double x)
        : pos(str), xVal(x), ok(true) {}

    void skipWs() {
        while (*pos == ' ' || *pos == '\t') { ++pos; }
    }

    double parseExpr() {
        double val = parseTerm();
        skipWs();
        while (*pos == '+' || *pos == '-') {
            const char op = *pos++;
            const double rhs = parseTerm();
            val = (op == '+') ? (val + rhs) : (val - rhs);
            skipWs();
        }
        return val;
    }

    double parseTerm() {
        double val = parseFactor();
        skipWs();
        while (*pos == '*' || *pos == '/') {
            const char op = *pos++;
            const double rhs = parseFactor();
            if (op == '/') {
                if (rhs == 0.0) { ok = false; return 0.0; }
                val /= rhs;
            } else {
                val *= rhs;
            }
            skipWs();
        }
        return val;
    }

    double parseFactor() {
        skipWs();
        if (*pos == '-') { ++pos; return -parseFactor(); }
        if (*pos == '(') {
            ++pos;
            const double val = parseExpr();
            skipWs();
            if (*pos == ')') { ++pos; } else { ok = false; }
            return val;
        }
        if (*pos == 'x' || *pos == 'X') { ++pos; return xVal; }
        if (*pos == '.' || (*pos >= '0' && *pos <= '9')) {
            char *end = nullptr;
            const double val = std::strtod(pos, &end);
            if (end == pos) { ok = false; return 0.0; }
            pos = end;
            return val;
        }
        ok = false;
        return 0.0;
    }
};

/**
 * @brief Evaluates @p expr with 'x' substituted by @p x.
 * @return Computed value, or @p x if the expression is empty or fails to parse.
 */
inline double evalEuExpression(const QString &expr, double x)
{
    if (expr.isEmpty()) { return x; }
    const QByteArray utf8 = expr.toUtf8();
    EuParser p(utf8.constData(), x);
    const double result = p.parseExpr();
    return p.ok ? result : x;
}

/**
 * @brief Converts a raw 12-bit ADC count to engineering units.
 *
 * Steps: raw → voltage (raw & 0x0FFF) × 2.5 / 4095 → EU via @p euExpression.
 *
 * @param raw          Raw ADC value (only the lower 12 bits are used).
 * @param euExpression Arithmetic expression string with 'x' = voltage.
 * @return Engineering-unit value.
 */
inline double adcToEu(U16BIT raw, const QString &euExpression)
{
    static constexpr double ADC_REF   = 2.5;
    static constexpr double ADC_SCALE = 4095.0; /* 0x0FFF */
    const double voltage = static_cast<double>(raw & 0x0FFFU) * ADC_REF / ADC_SCALE;
    return evalEuExpression(euExpression, voltage);
}

#endif /* DP_COMMON_EUEXPRPARSER_H */
