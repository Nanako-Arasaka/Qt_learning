-- T7 城市公共资源（场馆/自习室）预约与信用管控 - MySQL 建表与演示数据
CREATE DATABASE IF NOT EXISTS venue_credit DEFAULT CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci;
USE venue_credit;

-- 用户信用档案（identity_no 为身份证/学号，供 C++ 哈希表映射）
CREATE TABLE IF NOT EXISTS users (
    id           BIGINT PRIMARY KEY AUTO_INCREMENT,
    identity_no  VARCHAR(32) NOT NULL UNIQUE,
    name         VARCHAR(64) NOT NULL,
    credit_score INT         NOT NULL DEFAULT 100,
    updated_at   DATETIME    NOT NULL DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP
) ENGINE=InnoDB;

-- 公共资源表（抽象 Resource -> Seat / Court）
CREATE TABLE IF NOT EXISTS resources (
    id            BIGINT PRIMARY KEY AUTO_INCREMENT,
    code          VARCHAR(32) NOT NULL UNIQUE,
    name          VARCHAR(64) NOT NULL,
    resource_type ENUM('SEAT', 'COURT') NOT NULL,
    zone          VARCHAR(64) NOT NULL,
    has_power     TINYINT(1)  NOT NULL DEFAULT 0, -- Seat 属性
    max_players   INT         NOT NULL DEFAULT 1  -- Court 属性
) ENGINE=InnoDB;

-- 预约单表（状态机：RESERVED 预约中 / IN_USE 使用中 / COMPLETED 已完成 / VIOLATED 已违约）
CREATE TABLE IF NOT EXISTS reservations (
    id               BIGINT PRIMARY KEY AUTO_INCREMENT,
    reservation_no   VARCHAR(40) NOT NULL UNIQUE,
    identity_no      VARCHAR(32) NOT NULL,
    resource_id      BIGINT      NOT NULL,
    start_time       DATETIME    NOT NULL,
    end_time         DATETIME    NOT NULL,
    checkin_deadline DATETIME    NOT NULL,
    state            ENUM('RESERVED', 'IN_USE', 'COMPLETED', 'VIOLATED') NOT NULL DEFAULT 'RESERVED',
    created_at       DATETIME    NOT NULL DEFAULT CURRENT_TIMESTAMP,
    CONSTRAINT fk_res_user     FOREIGN KEY (identity_no) REFERENCES users(identity_no),
    CONSTRAINT fk_res_resource FOREIGN KEY (resource_id) REFERENCES resources(id),
    INDEX idx_res_time (resource_id, start_time, end_time),
    INDEX idx_res_deadline (state, checkin_deadline)
) ENGINE=InnoDB;

-- 信用流水表（扣分与写流水同事务完成）
CREATE TABLE IF NOT EXISTS credit_ledger (
    id             BIGINT PRIMARY KEY AUTO_INCREMENT,
    identity_no    VARCHAR(32)  NOT NULL,
    reservation_no VARCHAR(40)  NULL,
    delta          INT          NOT NULL,
    score_after    INT          NOT NULL,
    reason         VARCHAR(128) NOT NULL,
    created_at     DATETIME     NOT NULL DEFAULT CURRENT_TIMESTAMP,
    CONSTRAINT fk_ledger_user FOREIGN KEY (identity_no) REFERENCES users(identity_no),
    INDEX idx_ledger_identity (identity_no, created_at)
) ENGINE=InnoDB;

-- 演示数据
INSERT INTO users (identity_no, name, credit_score) VALUES
('20230001', '张同学', 100),
('20230002', '李同学', 75),
('20230003', '王同学（低分受限）', 45)
ON DUPLICATE KEY UPDATE name = VALUES(name);

INSERT INTO resources (code, name, resource_type, zone, has_power, max_players) VALUES
('ST-A01', '自习室 A01', 'SEAT',  '图书馆 3F', 1, 1),
('ST-A02', '自习室 A02', 'SEAT',  '图书馆 3F', 1, 1),
('ST-A03', '自习室 A03', 'SEAT',  '图书馆 3F', 0, 1),
('CT-01',  '羽毛球 1号场', 'COURT', '体育馆 1F', 0, 4),
('CT-02',  '羽毛球 2号场', 'COURT', '体育馆 1F', 0, 4),
('CT-03',  '篮球半场 A',   'COURT', '体育馆 2F', 0, 10)
ON DUPLICATE KEY UPDATE name = VALUES(name);
