
-- create database ThreatLens;

create sequence seq_whitelist_id
	start with 1
	increment by 1
	maxvalue 99999999999
	nocycle;

create sequence seq_blacklist_id
	start with 1
	increment by 1
	maxvalue 99999999999
	nocycle;

create sequence seq_timezone_id
	start with 1
	increment by 1
	maxvalue 999999
	nocycle;

CREATE TABLE packet_detection_logs (
    log_id BIGINT NOT NULL AUTO_INCREMENT PRIMARY KEY COMMENT '로그 ID',
    detected_at DATETIME(6) NOT NULL DEFAULT CURRENT_TIMESTAMP(6) COMMENT '탐지 시간',
    src_ip VARCHAR(45) NOT NULL COMMENT '출발지 IP',
    dst_ip VARCHAR(45) NOT NULL COMMENT '목적지 IP',
    src_port INT NOT NULL COMMENT '출발지 PORT',
    dst_port INT NOT NULL COMMENT '목적지 PORT',
    protocol TINYINT NOT NULL COMMENT 'IANA 표준 프로토콜 번호(TCP: 6, UDP: 17)',
    -- ttl TINYINT NOT NULL COMMENT 'Time To Live',
    ttl TINYINT UNSIGNED NOT NULL COMMENT 'Time To Live',    --  128 인식 시키기 위해 TINYINT UNSIGNED 로 변경
    matched_type TINYINT NOT NULL COMMENT '1: 화이트, 2: 블랙, 3: AI',
    policy_id CHAR(12) NULL DEFAULT NULL COMMENT '매칭된 정책 아이디',                       -- // 
    action_taken TINYINT NOT NULL COMMENT '1: 안전, 2: 경고, 3: 차단',
    ai_version VARCHAR(20) NULL DEFAULT NULL COMMENT 'AI 모델 버전',                        -- // 
    ai_score DECIMAL(3,2) NULL DEFAULT NULL COMMENT 'AI 예측 위험도 (0.00 ~ 1.00)',         -- // 
    threshold DECIMAL(3,2) NULL DEFAULT NULL COMMENT '차단 임계값',                         -- //   
    domain VARCHAR(512) NOT NULL COMMENT '도메인',
    request_url TEXT NOT NULL COMMENT 'URL 전체',
    src_mac CHAR(17) NOT NULL COMMENT '출발지 MAC',
    dst_mac CHAR(17) NOT NULL COMMENT '목적지 MAC',
    description TEXT NULL DEFAULT NULL COMMENT '메모',

    INDEX idx_detected_at (detected_at),
    INDEX idx_matched_type (matched_type),
    INDEX idx_domain (domain)
);

CREATE TABLE access_time_policies (
    time_zone_id CHAR(8) NOT NULL PRIMARY KEY COMMENT '타임존 ID',
    time_zone_name VARCHAR(100) NOT NULL COMMENT '타임존 이름',
    utc TINYINT NOT NULL DEFAULT 9 COMMENT 'UTC 오프셋 (한국: 9)',
    start_time TIME NOT NULL COMMENT '시작 시간',
    end_time TIME NOT NULL COMMENT '끝 시간',
    days_of_week TINYINT NOT NULL DEFAULT 127 COMMENT '적용 요일 비트 (일:1, 월:2, 화:4, 수:8, 목:16, 금:32, 토:64)',
    creator_id INT NOT NULL COMMENT '작성자, 관리자ID',
    created_at DATETIME(6) NOT NULL DEFAULT CURRENT_TIMESTAMP(6) COMMENT '등록 시간',
    updator_id INT NOT NULL COMMENT '수정자, 관리자ID',
    updated_at DATETIME(6) NOT NULL DEFAULT CURRENT_TIMESTAMP(6) ON UPDATE CURRENT_TIMESTAMP(6) COMMENT '수정 시간',
    description TEXT NULL DEFAULT NULL COMMENT '메모',

    CONSTRAINT fk_tz_creator FOREIGN KEY (creator_id) REFERENCES auth_user (id) ON UPDATE CASCADE,
    CONSTRAINT fk_tz_updator FOREIGN KEY (updator_id) REFERENCES auth_user (id) ON UPDATE CASCADE
);  -- TODO : time_zone_name, days_of_week, start_time/end_time 등에 인덱스 추가 ?

/*
INSERT INTO access_time_policies (time_zone_id, time_zone_name, ...)
VALUES (
    CONCAT('tz', LPAD(NEXT VALUE FOR seq_timezone_id, 6, '0')),
    '학교 수업 시간', ...
); 이런 식으로 넣으면 시퀀스 사용해서 쉽게 넣을 수 있음
*/

CREATE TABLE admin_access_logs (
    id BIGINT NOT NULL AUTO_INCREMENT PRIMARY KEY COMMENT '로그인 로그 ID',
    login_id VARCHAR(150) NOT NULL COMMENT '로그인 시도 아이디',
    admin_user int NULL COMMENT 'auth_user 테이블의 ID',
    login_at DATETIME(6) NOT NULL DEFAULT CURRENT_TIMESTAMP(6) COMMENT '로그인 시도 시간',
    ip_address VARCHAR(45) NOT NULL COMMENT '로그인 시도 IP',
    is_success TINYINT(1) NOT NULL DEFAULT 1 COMMENT '로그인 성공 여부 (0: 실패, 1: 성공)',
    CONSTRAINT fk_admin_user FOREIGN KEY (admin_user) REFERENCES auth_user (id)
);

CREATE TABLE white_list_policies(
    policy_id CHAR(12) NOT NULL PRIMARY KEY COMMENT '정책 ID',
    policy_name VARCHAR(50) NOT NULL UNIQUE KEY COMMENT '정책 이름',
    domain VARCHAR(512) NOT NULL UNIQUE KEY COMMENT '허용 도메인',
    is_apply TINYINT NOT NULL DEFAULT 1 COMMENT '0: 미적용, 1: 적용, -1: 삭제',
    creator_id INT NOT NULL COMMENT '작성자, 관리자ID',
    created_at DATETIME(6) NOT NULL DEFAULT CURRENT_TIMESTAMP(6) COMMENT '등록 시간',
    updator_id INT NOT NULL COMMENT '수정자, 관리자ID',
    updated_at DATETIME(6) NOT NULL DEFAULT CURRENT_TIMESTAMP(6) ON UPDATE CURRENT_TIMESTAMP(6) COMMENT '수정 시간',
    description TEXT NULL DEFAULT NULL COMMENT '메모',

    CONSTRAINT fk_wl_creator FOREIGN KEY (creator_id) REFERENCES auth_user (id) ON UPDATE CASCADE,
    CONSTRAINT fk_wl_updator FOREIGN KEY (updator_id) REFERENCES auth_user (id) ON UPDATE CASCADE
);

/*
INSERT INTO white_list_policies (policy_id, policy_name, domain, ...)
VALUES (
    CONCAT('w', LPAD(NEXT VALUE FOR seq_whitelist_id, 11, '0')), 
    '네이버', 'naver.com', ...
); 이런 식으로 넣으면 시퀀스 사용해서 쉽게 넣을 수 있음
*/

CREATE TABLE black_list_policies(
    policy_id CHAR(12) NOT NULL PRIMARY KEY COMMENT '정책 ID',
    policy_name VARCHAR(50) NOT NULL UNIQUE KEY COMMENT '정책 이름',
    domain VARCHAR(512) NULL UNIQUE KEY DEFAULT NULL COMMENT '차단 도메인',
    regex_pattern VARCHAR(512) NULL DEFAULT NULL COMMENT '차단 정규 표현식',
    is_apply TINYINT NOT NULL DEFAULT 1 COMMENT '0: 미적용, 1: 적용, -1: 삭제',
    is_temporary TINYINT(1) NOT NULL DEFAULT 1 COMMENT '0: 영구, 1: 임시',
    expired_at DATETIME(6) NULL DEFAULT NULL COMMENT '임시 정책 기간',
    time_zone_id CHAR(8) NULL DEFAULT NULL COMMENT '타임존 ID',
    danger_level TINYINT NOT NULL DEFAULT 1 COMMENT '1: 경고, 2: 차단',
    category VARCHAR(50) NOT NULL COMMENT '정책 구별 범주',
    created_source TINYINT NOT NULL COMMENT '1: 관리자, 2: AI 추론 결과',
    creator_id INT NOT NULL COMMENT '작성자, 관리자ID',
    created_at DATETIME(6) NOT NULL DEFAULT CURRENT_TIMESTAMP(6) COMMENT '등록 시간',
    updator_id INT NOT NULL COMMENT '수정자, 관리자ID',
    updated_at DATETIME(6) NOT NULL DEFAULT CURRENT_TIMESTAMP(6) ON UPDATE CURRENT_TIMESTAMP(6) COMMENT '수정 시간',
    description TEXT NULL DEFAULT NULL COMMENT '메모',

    CONSTRAINT chk_domain_or_regex CHECK (
            (domain IS NOT NULL AND regex_pattern IS NULL)
            OR (domain IS NULL AND regex_pattern IS NOT NULL)
        ),
    CONSTRAINT fk_tz_id FOREIGN KEY (time_zone_id) REFERENCES access_time_policies (time_zone_id) ON UPDATE CASCADE ON DELETE SET NULL,
    CONSTRAINT fk_bl_creator FOREIGN KEY (creator_id) REFERENCES auth_user (id) ON UPDATE CASCADE,
    CONSTRAINT fk_bl_updator FOREIGN KEY (updator_id) REFERENCES auth_user (id) ON UPDATE CASCADE
);
