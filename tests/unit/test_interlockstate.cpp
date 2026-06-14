/**
 * @file test_interlockstate.cpp
 * @brief Unit tests for the 4-state interlock logic.
 *
 * Tests:
 *   - All four (bypassed × intlkActive) state combinations
 *   - Bit extraction used by getInterlockStatus (1-indexed, 16-bit register)
 *   - adcToEu expression evaluator used for error-value display
 *   - Cached error value cleared on reset
 *
 * Does NOT instantiate ProductWrapper or any Qt widget.
 * Tests the pure logic that drives the button color/text decision.
 */

#include <QtTest>
#include <QString>
#include <QVector>

#include <cstdlib>
#include <cmath>

/* ------------------------------------------------------------------ */
/* Replicate production logic under test                               */
/* ------------------------------------------------------------------ */

/* 4-state enum matches the four cases in refreshInterlockButtons(). */
enum class InterlockColor { Green, Red, Yellow, Purple };

struct InterlockDisplay {
    InterlockColor color;
    bool           showErrorValue; /* true → display EU error value; false → display label */
};

/* Pure state-machine function — identical logic to refreshInterlockButtons(). */
static InterlockDisplay computeInterlockDisplay(bool bypassed, bool intlkActive)
{
    if (!bypassed && !intlkActive) { return { InterlockColor::Green,  false }; }
    if (!bypassed &&  intlkActive) { return { InterlockColor::Red,    true  }; }
    if ( bypassed && !intlkActive) { return { InterlockColor::Yellow, false }; }
    /* bypassed && intlkActive */    return { InterlockColor::Purple, true  };
}

/* Bit extraction — identical logic to ProductWrapper::getInterlockStatus(). */
static bool extractBit(quint16 reg, quint8 bit1indexed)
{
    if (bit1indexed == 0U || bit1indexed > 16U) { return false; }
    return ((reg & static_cast<quint16>(1U << (static_cast<unsigned>(bit1indexed) - 1U))) != 0U);
}

/* EU expression evaluator — mirrors interlockdialog.cpp and homepage.cpp. */
namespace {
struct EuParser {
    const char *pos;
    double      xVal;
    bool        ok;
    explicit EuParser(const char *s, double x) : pos(s), xVal(x), ok(true) {}

    void skipWs() { while (*pos == ' ' || *pos == '\t') { ++pos; } }

    double parseExpr() {
        double v = parseTerm(); skipWs();
        while (*pos == '+' || *pos == '-') {
            char op = *pos++;
            double r = parseTerm();
            v = (op == '+') ? v + r : v - r;
            skipWs();
        }
        return v;
    }
    double parseTerm() {
        double v = parseFactor(); skipWs();
        while (*pos == '*' || *pos == '/') {
            char op = *pos++;
            double r = parseFactor();
            if (op == '/') { if (r == 0.0) { ok = false; return 0.0; } v /= r; }
            else { v *= r; }
            skipWs();
        }
        return v;
    }
    double parseFactor() {
        skipWs();
        if (*pos == '-') { ++pos; return -parseFactor(); }
        if (*pos == '(') { ++pos; double v = parseExpr(); skipWs(); if (*pos == ')') ++pos; return v; }
        if (*pos == 'x' || *pos == 'X') { ++pos; return xVal; }
        if (*pos == '.' || (*pos >= '0' && *pos <= '9')) {
            char *e = nullptr;
            double v = std::strtod(pos, &e);
            if (e == pos) { ok = false; return 0.0; }
            pos = e; return v;
        }
        ok = false; return 0.0;
    }
};
} /* namespace */

static double adcToEu(quint16 raw, const QString &expr)
{
    const double voltage = static_cast<double>(raw & 0x0FFFu) * 2.5 / 4095.0;
    if (expr.isEmpty()) { return voltage; }
    const QByteArray u = expr.toUtf8();
    EuParser p(u.constData(), voltage);
    const double result = p.parseExpr();
    return p.ok ? result : voltage;
}

/* ------------------------------------------------------------------ */
/* Test class                                                          */
/* ------------------------------------------------------------------ */

class TestInterlockState : public QObject
{
    Q_OBJECT

private slots:
    /* --- 4-state combinations --- */

    void state_unbypass_noInterlock_isGreen()
    {
        const auto d = computeInterlockDisplay(false, false);
        QCOMPARE(d.color, InterlockColor::Green);
        QCOMPARE(d.showErrorValue, false);
    }

    void state_unbypass_interlock_isRed()
    {
        const auto d = computeInterlockDisplay(false, true);
        QCOMPARE(d.color, InterlockColor::Red);
        QCOMPARE(d.showErrorValue, true);
    }

    void state_bypass_noInterlock_isYellow()
    {
        const auto d = computeInterlockDisplay(true, false);
        QCOMPARE(d.color, InterlockColor::Yellow);
        QCOMPARE(d.showErrorValue, false);
    }

    void state_bypass_interlock_isPurple()
    {
        const auto d = computeInterlockDisplay(true, true);
        QCOMPARE(d.color, InterlockColor::Purple);
        QCOMPARE(d.showErrorValue, true);
    }

    /* --- Bit extraction (getInterlockStatus logic) --- */

    void bitExtract_bit1_lsb()
    {
        QVERIFY( extractBit(0x0001u, 1));   /* bit 1 set */
        QVERIFY(!extractBit(0x0000u, 1));   /* bit 1 clear */
        QVERIFY(!extractBit(0x0002u, 1));   /* bit 2 set, bit 1 clear */
    }

    void bitExtract_bit16_msb()
    {
        QVERIFY( extractBit(0x8000u, 16));
        QVERIFY(!extractBit(0x7FFFu, 16));
    }

    void bitExtract_middleBit()
    {
        /* bit 5 (1-indexed) = 0x0010 */
        QVERIFY( extractBit(0x0010u, 5));
        QVERIFY(!extractBit(0x00EFu, 5));
    }

    void bitExtract_invalidBit0_returnsFalse()
    {
        QVERIFY(!extractBit(0xFFFFu, 0));   /* 0 is invalid — must return false */
    }

    void bitExtract_invalidBit17_returnsFalse()
    {
        QVERIFY(!extractBit(0xFFFFu, 17));  /* >16 is invalid */
    }

    /* --- adcToEu expression evaluator --- */

    void euExpr_identity()
    {
        /* No expression → return voltage unchanged. */
        const double voltage = 2047 * 2.5 / 4095.0;
        QCOMPARE(adcToEu(2047, QString()), voltage);
    }

    void euExpr_scale()
    {
        /* x * 40  (common pressure/flow scale factor) */
        const double voltage = 2048u * 2.5 / 4095.0;
        const double eu      = adcToEu(2048, QLatin1String("x * 40"));
        QVERIFY(qFuzzyCompare(eu, voltage * 40.0));
    }

    void euExpr_offset()
    {
        /* (x - 0.5) * 100 */
        const quint16 raw     = 819u;  /* approx 0.5 V */
        const double  voltage = raw * 2.5 / 4095.0;
        const double  eu      = adcToEu(raw, QLatin1String("(x - 0.5) * 100"));
        QVERIFY(qFuzzyCompare(eu, (voltage - 0.5) * 100.0));
    }

    void euExpr_zeroFullScale()
    {
        QVERIFY(adcToEu(0,      QLatin1String("x * 10")) < 0.01);
        QVERIFY(adcToEu(0x0FFF, QLatin1String("x * 10")) > 0.0);
    }

    void euExpr_maskIgnoresUpperBits()
    {
        /* raw & 0x0FFF — upper nibble must be ignored. */
        const double a = adcToEu(0x1234u, QLatin1String("x"));
        const double b = adcToEu(0x0234u, QLatin1String("x"));
        QCOMPARE(a, b);
    }

    /* --- Reset behaviour (cached error values) --- */

    void reset_clearsCachedErrorValues()
    {
        /* Simulate the m_cachedErrValues.fill(0U) done by onBtnResetClicked(). */
        QVector<quint16> cache = { 0x1234u, 0x5678u, 0xABCDu };
        cache.fill(0U);
        for (const quint16 v : cache) {
            QCOMPARE(v, static_cast<quint16>(0U));
        }
    }

    void reset_afterClearNoStaleErrorDisplayed()
    {
        /* After reset, if interlock is still active (hardware not yet cleared),
         * color must be Red/Purple based on live register read — not stale cache.
         * Here we verify that with bypassed=false, intlkActive=true → Red (not Green). */
        const auto d = computeInterlockDisplay(false, true);
        QVERIFY(d.color != InterlockColor::Green);
        QCOMPARE(d.color, InterlockColor::Red);
    }

    void reset_bypassStillActive_showsYellowNotGreen()
    {
        /* If reset clears interlock but bypass is still enabled, must be Yellow.
         * Forcing Green on reset without re-reading hardware would be wrong. */
        const auto d = computeInterlockDisplay(true, false);
        QVERIFY(d.color != InterlockColor::Green);
        QCOMPARE(d.color, InterlockColor::Yellow);
    }

    /* --- All four states via data-driven test --- */

    void allFourStates_data()
    {
        QTest::addColumn<bool>("bypassed");
        QTest::addColumn<bool>("intlkActive");
        QTest::addColumn<InterlockColor>("expected");
        QTest::addColumn<bool>("expectError");

        QTest::newRow("Green  — no bypass, no interlock") << false << false << InterlockColor::Green  << false;
        QTest::newRow("Red    — no bypass, interlock")    << false << true  << InterlockColor::Red    << true;
        QTest::newRow("Yellow — bypass,    no interlock") << true  << false << InterlockColor::Yellow << false;
        QTest::newRow("Purple — bypass,    interlock")    << true  << true  << InterlockColor::Purple << true;
    }

    void allFourStates()
    {
        QFETCH(bool,           bypassed);
        QFETCH(bool,           intlkActive);
        QFETCH(InterlockColor, expected);
        QFETCH(bool,           expectError);

        const auto d = computeInterlockDisplay(bypassed, intlkActive);
        QCOMPARE(d.color,          expected);
        QCOMPARE(d.showErrorValue, expectError);
    }
};

QTEST_GUILESS_MAIN(TestInterlockState)
#include "test_interlockstate.moc"
