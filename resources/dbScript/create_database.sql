-- create_database.sql
-- Baseline schema v1.0 — all tables created with IF NOT EXISTS (idempotent).

CREATE TABLE IF NOT EXISTS config_adc (
    parameter_id             INTEGER PRIMARY KEY AUTOINCREMENT,
    sequence_no              INTEGER     NOT NULL DEFAULT 1,
    parameter_name           VARCHAR(20) NOT NULL DEFAULT '',
    unit                     VARCHAR(10) NOT NULL DEFAULT '',
    minimum                  DOUBLE      NOT NULL DEFAULT 0.0,
    maximum                  DOUBLE      NOT NULL DEFAULT 0.0,
    eu_expression            VARCHAR(20) NOT NULL DEFAULT 'x',
    obs_value_reg_addr       VARCHAR(4)  NOT NULL DEFAULT '0000',
    err_value_reg_addr       VARCHAR(4)  NOT NULL DEFAULT '0000',
    interlock_reg_addr       VARCHAR(4)  NOT NULL DEFAULT '0000',
    interlock_status_bit     INTEGER     NOT NULL DEFAULT 1,
    bypass_reg_addr          VARCHAR(4)  NOT NULL DEFAULT '0000',
    bypass_bit               INTEGER     NOT NULL DEFAULT 1,
    interlock_reset_reg_addr VARCHAR(4)  NOT NULL DEFAULT '0000',
    reset_bit                INTEGER     NOT NULL DEFAULT 1
);

CREATE TABLE IF NOT EXISTS config_dac (
    parameter_id        INTEGER PRIMARY KEY AUTOINCREMENT,
    sequence_no         INTEGER     NOT NULL DEFAULT 0,
    parameter_name      VARCHAR(20) NOT NULL DEFAULT '',
    unit                VARCHAR(10) NOT NULL DEFAULT '',
    minimum             DOUBLE      NOT NULL DEFAULT 0.0,
    maximum             DOUBLE      NOT NULL DEFAULT 0.0,
    eu_expression       VARCHAR(20) NOT NULL DEFAULT 'x',
    set_value_reg_addr  VARCHAR(4)  NOT NULL DEFAULT '0000',
    dac_enable_reg_addr VARCHAR(4)  NOT NULL DEFAULT '0000',
    dac_enable_bit      INTEGER     NOT NULL DEFAULT 1
);

CREATE TABLE IF NOT EXISTS config_discrete_out (
    parameter_id    INTEGER PRIMARY KEY AUTOINCREMENT,
    sequence_no     INTEGER     NOT NULL DEFAULT 0,
    parameter_name  VARCHAR(20) NOT NULL DEFAULT '',
    enable_reg_addr VARCHAR(4)  NOT NULL DEFAULT '0000',
    enable_bit      INTEGER     NOT NULL DEFAULT 1,
    status_reg_addr VARCHAR(4)  NOT NULL DEFAULT '0000',
    status_bit      INTEGER     NOT NULL DEFAULT 1
);

CREATE TABLE IF NOT EXISTS config_discrete_in (
    parameter_id    INTEGER PRIMARY KEY AUTOINCREMENT,
    sequence_no     INTEGER     NOT NULL DEFAULT 0,
    parameter_name  VARCHAR(20) NOT NULL DEFAULT '',
    status_reg_addr VARCHAR(4)  NOT NULL DEFAULT '0000',
    status_bit      INTEGER     NOT NULL DEFAULT 1
);

CREATE TABLE IF NOT EXISTS config_summary (
    product_id        TEXT NOT NULL DEFAULT '',
    prod_type_id      TEXT NOT NULL DEFAULT '',
    app_maj_ver       TEXT NOT NULL DEFAULT '',
    app_min_ver       TEXT NOT NULL DEFAULT '',
    db_schema_version TEXT NOT NULL DEFAULT '',
    timestamp         TEXT NOT NULL DEFAULT '',
    summary_json      TEXT NOT NULL DEFAULT ''
);
