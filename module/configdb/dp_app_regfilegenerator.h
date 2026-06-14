/**
 * @file dp_app_regfilegenerator.h
 * @brief Generates register definition files from the active configuration database.
 *
 * Reads config_adc, config_dac, config_discrete_out, and config_discrete_in from the
 * named ConfigDatabase connection and produces three output files in outputDir:
 *
 *   <PRODUCT_ID_UPPER>_REGISTERS.h   — C preprocessor macros, hex addresses + bit positions
 *   <PRODUCT_ID_UPPER>_REGISTERS.csv — Flat table: Parameter Name, Register Type,
 *                                      Register Address, Bit Position, Description
 *   <PRODUCT_ID_UPPER>_REGISTERS.json — Machine-readable JSON array of register objects
 *
 * Requires ConfigDatabase::isOpen() == true before calling generate().
 */

#ifndef DP_APP_REGFILEGENERATOR_H
#define DP_APP_REGFILEGENERATOR_H

#include "common/Types.h"
#include "common/ErrorCode.h"

#include <QString>

/**
 * @class RegisterFileGenerator
 * @brief Static utility that generates register definition files from ConfigDatabase.
 *
 * All methods are static; no instances are created.
 */
class RegisterFileGenerator
{
public:
    /**
     * @brief Generates register definition files into outputDir.
     *
     * Queries all four config tables, computes macro names, and writes .h, .csv, and .json.
     * outputDir is created via QDir::mkpath() if it does not exist.
     * Existing files in outputDir are overwritten.
     *
     * @param outputDir  Absolute path to the output directory.
     * @param productId  Product identifier from settings.ini (e.g. "dp_app").
     * @return ERR_SUCCESS if all three files are written successfully.
     * @return ERR_NOT_INITIALIZED if ConfigDatabase is not open.
     * @return ERR_FAILURE if a query or file-write operation fails.
     */
    static S32BIT generate(const QString &outputDir, const QString &productId);

private:
    RegisterFileGenerator()  = delete;
    ~RegisterFileGenerator() = delete;
};

#endif /* DP_APP_REGFILEGENERATOR_H */
