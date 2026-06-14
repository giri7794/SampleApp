/**
 * @file dp_app_regfilegenerator.cpp
 * @brief Register definition file generator implementation.
 */

#include "dp_app_regfilegenerator.h"
#include "dp_app_configdb.h"

#include <QSqlDatabase>
#include <QSqlQuery>
#include <QFile>
#include <QDir>
#include <QTextStream>
#include <QDateTime>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QVector>

/* ------------------------------------------------------------------ */
/* Internal types                                                      */
/* ------------------------------------------------------------------ */

namespace {

struct RegEntry {
    QString macroName;    /**< Full #define name, e.g. DP_APP_REG_ADC_PRESS_OBS_ADDR */
    QString macroValue;   /**< "0xNNNN" for addresses, decimal string for bit positions */
    QString regType;      /**< Short type tag for CSV/JSON, e.g. "ADC_OBS" */
    QString hexAddress;   /**< Register address as "0xNNNN" (addresses and bit-entries) */
    int     bitPos;       /**< -1 = address macro; >=1 = bit position macro */
    QString paramName;    /**< Unsanitised parameter name from the database */
    QString description;
};

/* Sanitise a parameter name to UPPER_SNAKE_CASE for use in macro names. */
static QString sanitize(const QString &name)
{
    QString result = name.trimmed().toUpper();
    const int len = result.length();
    for (int i = 0; i < len; ++i) {
        if (!result.at(i).isLetterOrNumber()) {
            result[i] = QLatin1Char('_');
        }
    }
    return result;
}

/* Format a 4-char hex string stored in the DB as "0xNNNN". */
static QString fmtHex(const QString &raw)
{
    bool ok = false;
    const uint v = raw.trimmed().toUInt(&ok, 16);
    return ok
        ? QString("0x%1").arg(v, 4, 16, QChar('0')).toUpper()
        : QLatin1String("0x0000");
}

static void addAddr(QVector<RegEntry> &entries,
                    const QString &macroName, const QString &rawAddr,
                    const QString &regType,   const QString &paramName,
                    const QString &description)
{
    RegEntry e;
    e.macroName   = macroName;
    e.macroValue  = fmtHex(rawAddr);
    e.regType     = regType;
    e.hexAddress  = fmtHex(rawAddr);
    e.bitPos      = -1;
    e.paramName   = paramName;
    e.description = description;
    entries.append(e);
}

static void addBit(QVector<RegEntry> &entries,
                   const QString &macroName, const QString &rawAddr, int bit,
                   const QString &regType,   const QString &paramName,
                   const QString &description)
{
    RegEntry e;
    e.macroName   = macroName;
    e.macroValue  = QString::number(bit);
    e.regType     = regType;
    e.hexAddress  = fmtHex(rawAddr);
    e.bitPos      = bit;
    e.paramName   = paramName;
    e.description = description;
    entries.append(e);
}

/* ------------------------------------------------------------------ */
/* File writers                                                        */
/* ------------------------------------------------------------------ */

static S32BIT writeHeader(const QString &outputDir, const QString &productId,
                          const QVector<RegEntry> &entries)
{
    const QString productUpper = sanitize(productId);
    const QString guard        = productUpper + QLatin1String("_REGISTERS_H");
    const QString fileName     = outputDir + QLatin1Char('/') +
                                 productUpper + QLatin1String("_REGISTERS.h");

    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) { return ERR_FAILURE; }

    QTextStream out(&file);
    out.setEncoding(QStringConverter::Utf8);

    /* Compute column width for value alignment. */
    int maxLen = 0;
    for (const RegEntry &e : entries) {
        if (e.macroName.length() > maxLen) { maxLen = e.macroName.length(); }
    }
    const int colWidth = maxLen + 4;

    const QString ts = QDateTime::currentDateTime().toString(
        QLatin1String("yyyy-MM-dd hh:mm:ss"));

    out << "/* AUTO-GENERATED — DO NOT EDIT */\n";
    out << "/* Generated: " << ts << "  Product: " << productId << " */\n";
    out << "\n";
    out << "#ifndef " << guard << "\n";
    out << "#define " << guard << "\n";

    QString currentSection;
    for (const RegEntry &e : entries) {
        /* Detect section: token between _REG_ and the next _ */
        const QString prefix = productUpper + QLatin1String("_REG_");
        QString section;
        if (e.macroName.startsWith(prefix)) {
            const QString tail = e.macroName.mid(prefix.length());
            section = tail.left(tail.indexOf(QLatin1Char('_')));
        }
        if (section != currentSection) {
            currentSection = section;
            out << "\n";
            const QString title = section + QLatin1String(" Parameters");
            const int barLen = 66;
            out << "/* " << QString(barLen, QLatin1Char('=')) << " */\n";
            out << "/* " << title.leftJustified(barLen) << " */\n";
            out << "/* " << QString(barLen, QLatin1Char('=')) << " */\n";
            out << "\n";
        }

        out << "#define " << e.macroName.leftJustified(colWidth) << e.macroValue << "\n";
    }

    out << "\n";
    out << "#endif /* " << guard << " */\n";
    file.close();
    return ERR_SUCCESS;
}

static S32BIT writeCsv(const QString &outputDir, const QString &productId,
                       const QVector<RegEntry> &entries)
{
    const QString productUpper = sanitize(productId);
    const QString fileName     = outputDir + QLatin1Char('/') +
                                 productUpper + QLatin1String("_REGISTERS.csv");

    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) { return ERR_FAILURE; }

    QTextStream out(&file);
    out.setEncoding(QStringConverter::Utf8);

    out << "Parameter Name,Register Type,Register Address,Bit Position,Description\n";
    for (const RegEntry &e : entries) {
        const QString bitStr = (e.bitPos >= 0)
                               ? QString::number(e.bitPos)
                               : QString();
        out << e.paramName    << ','
            << e.regType      << ','
            << e.hexAddress   << ','
            << bitStr         << ','
            << e.description  << '\n';
    }
    file.close();
    return ERR_SUCCESS;
}

static S32BIT writeJson(const QString &outputDir, const QString &productId,
                        const QVector<RegEntry> &entries)
{
    const QString productUpper = sanitize(productId);
    const QString fileName     = outputDir + QLatin1Char('/') +
                                 productUpper + QLatin1String("_REGISTERS.json");

    QJsonArray arr;
    for (const RegEntry &e : entries) {
        QJsonObject obj;
        obj[QLatin1String("parameterName")] = e.paramName;
        obj[QLatin1String("registerType")]  = e.regType;
        obj[QLatin1String("address")]       = e.hexAddress;
        obj[QLatin1String("bitPosition")]   = e.bitPos;
        obj[QLatin1String("description")]   = e.description;
        arr.append(obj);
    }

    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) { return ERR_FAILURE; }
    file.write(QJsonDocument(arr).toJson(QJsonDocument::Indented));
    file.close();
    return ERR_SUCCESS;
}

} /* anonymous namespace */

/* ------------------------------------------------------------------ */
/* Public API                                                          */
/* ------------------------------------------------------------------ */

S32BIT RegisterFileGenerator::generate(const QString &outputDir,
                                       const QString &productId)
{
    if (!ConfigDatabase::isOpen()) { return ERR_NOT_INITIALIZED; }

    if (!QDir().mkpath(outputDir)) { return ERR_FAILURE; }

    const QString prefix = sanitize(productId) + QLatin1String("_REG");

    QVector<RegEntry> entries;
    entries.reserve(64);

    QSqlQuery q(QSqlDatabase::database(
        QLatin1String(ConfigDatabase::CONNECTION_NAME)));

    /* ---- ADC parameters ---- */
    q.exec(QLatin1String(
        "SELECT parameter_name, obs_value_reg_addr, err_value_reg_addr,"
        "       interlock_reg_addr, interlock_status_bit,"
        "       bypass_reg_addr, bypass_bit,"
        "       interlock_reset_reg_addr, reset_bit"
        " FROM config_adc ORDER BY sequence_no"));

    while (q.next()) {
        const QString pName = q.value(0).toString();
        const QString pSan  = sanitize(pName);
        const QString base  = prefix + QLatin1String("_ADC_") + pSan;

        addAddr(entries, base + QLatin1String("_OBS_ADDR"),
                q.value(1).toString(), QLatin1String("ADC_OBS"), pName,
                QLatin1String("ADC Observation Value Register"));
        addAddr(entries, base + QLatin1String("_ERR_ADDR"),
                q.value(2).toString(), QLatin1String("ADC_ERR"), pName,
                QLatin1String("ADC Error Value Register"));
        addAddr(entries, base + QLatin1String("_INTLK_ADDR"),
                q.value(3).toString(), QLatin1String("ADC_INTLK"), pName,
                QLatin1String("ADC Interlock Status Register"));
        addBit (entries, base + QLatin1String("_INTLK_BIT"),
                q.value(3).toString(), q.value(4).toInt(),
                QLatin1String("ADC_INTLK_BIT"), pName,
                QLatin1String("ADC Interlock Status Bit (1-indexed)"));
        addAddr(entries, base + QLatin1String("_BYPASS_ADDR"),
                q.value(5).toString(), QLatin1String("ADC_BYPASS"), pName,
                QLatin1String("ADC Interlock Bypass Register"));
        addBit (entries, base + QLatin1String("_BYPASS_BIT"),
                q.value(5).toString(), q.value(6).toInt(),
                QLatin1String("ADC_BYPASS_BIT"), pName,
                QLatin1String("ADC Interlock Bypass Bit (1-indexed)"));
        addAddr(entries, base + QLatin1String("_RESET_ADDR"),
                q.value(7).toString(), QLatin1String("ADC_RESET"), pName,
                QLatin1String("ADC Interlock Reset Register"));
        addBit (entries, base + QLatin1String("_RESET_BIT"),
                q.value(7).toString(), q.value(8).toInt(),
                QLatin1String("ADC_RESET_BIT"), pName,
                QLatin1String("ADC Interlock Reset Bit (1-indexed)"));
    }

    /* ---- DAC parameters ---- */
    q.exec(QLatin1String(
        "SELECT parameter_name, set_value_reg_addr,"
        "       dac_enable_reg_addr, dac_enable_bit"
        " FROM config_dac ORDER BY sequence_no"));

    while (q.next()) {
        const QString pName = q.value(0).toString();
        const QString pSan  = sanitize(pName);
        const QString base  = prefix + QLatin1String("_DAC_") + pSan;

        addAddr(entries, base + QLatin1String("_SET_ADDR"),
                q.value(1).toString(), QLatin1String("DAC_SET"), pName,
                QLatin1String("DAC Set Value Register"));
        addAddr(entries, base + QLatin1String("_EN_ADDR"),
                q.value(2).toString(), QLatin1String("DAC_EN"), pName,
                QLatin1String("DAC Enable Register"));
        addBit (entries, base + QLatin1String("_EN_BIT"),
                q.value(2).toString(), q.value(3).toInt(),
                QLatin1String("DAC_EN_BIT"), pName,
                QLatin1String("DAC Enable Bit (1-indexed)"));
    }

    /* ---- Discrete Output parameters ---- */
    q.exec(QLatin1String(
        "SELECT parameter_name, enable_reg_addr, enable_bit,"
        "       status_reg_addr, status_bit"
        " FROM config_discrete_out ORDER BY sequence_no"));

    while (q.next()) {
        const QString pName = q.value(0).toString();
        const QString pSan  = sanitize(pName);
        const QString base  = prefix + QLatin1String("_DOUT_") + pSan;

        addAddr(entries, base + QLatin1String("_EN_ADDR"),
                q.value(1).toString(), QLatin1String("DOUT_EN"), pName,
                QLatin1String("Discrete Output Enable Register"));
        addBit (entries, base + QLatin1String("_EN_BIT"),
                q.value(1).toString(), q.value(2).toInt(),
                QLatin1String("DOUT_EN_BIT"), pName,
                QLatin1String("Discrete Output Enable Bit (1-indexed)"));
        addAddr(entries, base + QLatin1String("_STATUS_ADDR"),
                q.value(3).toString(), QLatin1String("DOUT_STATUS"), pName,
                QLatin1String("Discrete Output Status Register"));
        addBit (entries, base + QLatin1String("_STATUS_BIT"),
                q.value(3).toString(), q.value(4).toInt(),
                QLatin1String("DOUT_STATUS_BIT"), pName,
                QLatin1String("Discrete Output Status Bit (1-indexed)"));
    }

    /* ---- Discrete Input parameters ---- */
    q.exec(QLatin1String(
        "SELECT parameter_name, status_reg_addr, status_bit"
        " FROM config_discrete_in ORDER BY sequence_no"));

    while (q.next()) {
        const QString pName = q.value(0).toString();
        const QString pSan  = sanitize(pName);
        const QString base  = prefix + QLatin1String("_DIN_") + pSan;

        addAddr(entries, base + QLatin1String("_STATUS_ADDR"),
                q.value(1).toString(), QLatin1String("DIN_STATUS"), pName,
                QLatin1String("Discrete Input Status Register"));
        addBit (entries, base + QLatin1String("_STATUS_BIT"),
                q.value(1).toString(), q.value(2).toInt(),
                QLatin1String("DIN_STATUS_BIT"), pName,
                QLatin1String("Discrete Input Status Bit (1-indexed)"));
    }

    /* Write all three output files. */
    S32BIT rc = writeHeader(outputDir, productId, entries);
    if (rc != ERR_SUCCESS) { return rc; }
    rc = writeCsv(outputDir, productId, entries);
    if (rc != ERR_SUCCESS) { return rc; }
    return writeJson(outputDir, productId, entries);
}
