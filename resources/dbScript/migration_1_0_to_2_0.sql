-- Migration: schema 1.0 -> 2.0
-- Adds threshold register address columns to config_adc.
-- Adds runtime backup tables for the Configuration Page.

ALTER TABLE config_adc ADD COLUMN min_threshold_reg_addr VARCHAR(4) NOT NULL DEFAULT '0000';
ALTER TABLE config_adc ADD COLUMN max_threshold_reg_addr VARCHAR(4) NOT NULL DEFAULT '0000';

CREATE TABLE IF NOT EXISTS config_interlock_limits (
    parameter_id    INTEGER PRIMARY KEY AUTOINCREMENT,
    parameter_name  VARCHAR(20) NOT NULL DEFAULT '',
    user_min        DOUBLE      NOT NULL DEFAULT 0.0,
    user_max        DOUBLE      NOT NULL DEFAULT 0.0,
    last_updated    TEXT        NOT NULL DEFAULT ''
);

CREATE TABLE IF NOT EXISTS config_dac_runtime (
    parameter_id    INTEGER PRIMARY KEY AUTOINCREMENT,
    parameter_name  VARCHAR(20) NOT NULL DEFAULT '',
    user_value      DOUBLE      NOT NULL DEFAULT 0.0,
    last_updated    TEXT        NOT NULL DEFAULT ''
)
