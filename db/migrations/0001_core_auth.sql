-- Accounts, sessions and the tables authentication needs (docs/PRODUCT_SPEC.md §6).

CREATE TABLE governorates (
    id smallint PRIMARY KEY,
    name_ar text NOT NULL UNIQUE,
    name_en text NOT NULL UNIQUE
);

INSERT INTO governorates (id, name_en, name_ar) VALUES
    (1, 'Cairo', 'القاهرة'),
    (2, 'Giza', 'الجيزة'),
    (3, 'Alexandria', 'الإسكندرية'),
    (4, 'Qalyubia', 'القليوبية'),
    (5, 'Dakahlia', 'الدقهلية'),
    (6, 'Sharqia', 'الشرقية'),
    (7, 'Gharbia', 'الغربية'),
    (8, 'Monufia', 'المنوفية'),
    (9, 'Beheira', 'البحيرة'),
    (10, 'Kafr El Sheikh', 'كفر الشيخ'),
    (11, 'Damietta', 'دمياط'),
    (12, 'Port Said', 'بورسعيد'),
    (13, 'Ismailia', 'الإسماعيلية'),
    (14, 'Suez', 'السويس'),
    (15, 'North Sinai', 'شمال سيناء'),
    (16, 'South Sinai', 'جنوب سيناء'),
    (17, 'Red Sea', 'البحر الأحمر'),
    (18, 'Matrouh', 'مطروح'),
    (19, 'New Valley', 'الوادي الجديد'),
    (20, 'Faiyum', 'الفيوم'),
    (21, 'Beni Suef', 'بني سويف'),
    (22, 'Minya', 'المنيا'),
    (23, 'Asyut', 'أسيوط'),
    (24, 'Sohag', 'سوهاج'),
    (25, 'Qena', 'قنا'),
    (26, 'Luxor', 'الأقصر'),
    (27, 'Aswan', 'أسوان');

CREATE TABLE users (
    id bigint GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
    phone text NOT NULL UNIQUE CHECK (phone ~ '^\+201[0125][0-9]{8}$'),
    password_hash text NOT NULL,
    role text NOT NULL CHECK (role IN ('DONOR', 'CHARITY', 'ADMIN')),
    display_name text NOT NULL CHECK (char_length(display_name) BETWEEN 2 AND 60),
    locale text NOT NULL DEFAULT 'ar' CHECK (locale IN ('ar', 'en')),
    theme text NOT NULL DEFAULT 'system' CHECK (theme IN ('light', 'dark', 'system')),
    phone_verified_at timestamptz,
    status text NOT NULL DEFAULT 'ACTIVE' CHECK (status IN ('ACTIVE', 'SUSPENDED')),
    failed_logins integer NOT NULL DEFAULT 0 CHECK (failed_logins >= 0),
    locked_until timestamptz,
    created_at timestamptz NOT NULL DEFAULT now(),
    updated_at timestamptz NOT NULL DEFAULT now()
);

CREATE TABLE donor_profiles (
    user_id bigint PRIMARY KEY REFERENCES users (id) ON DELETE CASCADE,
    donor_type text NOT NULL CHECK (donor_type IN ('INDIVIDUAL', 'RESTAURANT')),
    restaurant_name text,
    governorate_id smallint REFERENCES governorates (id),
    city text,
    address text,
    CHECK (donor_type <> 'RESTAURANT' OR (restaurant_name IS NOT NULL AND address IS NOT NULL))
);

CREATE TABLE sessions (
    id bigint GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
    token_hash text NOT NULL UNIQUE,
    user_id bigint REFERENCES users (id) ON DELETE CASCADE,
    kind text NOT NULL CHECK (kind IN ('PRE_AUTH', 'AUTH')),
    csrf_token text NOT NULL,
    created_at timestamptz NOT NULL,
    last_seen_at timestamptz NOT NULL,
    expires_at timestamptz NOT NULL,
    ip text NOT NULL DEFAULT '',
    user_agent text NOT NULL DEFAULT '',
    CHECK ((kind = 'AUTH') = (user_id IS NOT NULL))
);
CREATE INDEX sessions_user_idx ON sessions (user_id);
CREATE INDEX sessions_expiry_idx ON sessions (expires_at);

CREATE TABLE otp_codes (
    id bigint GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
    phone text NOT NULL,
    purpose text NOT NULL CHECK (purpose IN ('SIGNUP', 'PASSWORD_RESET')),
    code_hash text NOT NULL,
    expires_at timestamptz NOT NULL,
    attempts integer NOT NULL DEFAULT 0 CHECK (attempts >= 0),
    consumed_at timestamptz
);
CREATE INDEX otp_codes_lookup_idx ON otp_codes (phone, purpose, id DESC);

CREATE TABLE rate_limit_buckets (
    key text NOT NULL,
    window_start timestamptz NOT NULL,
    count integer NOT NULL CHECK (count >= 0),
    PRIMARY KEY (key, window_start)
);

CREATE TABLE audit_log (
    id bigint GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
    actor_user_id bigint REFERENCES users (id) ON DELETE SET NULL,
    action text NOT NULL,
    target_type text NOT NULL,
    target_id text NOT NULL,
    details jsonb NOT NULL DEFAULT '{}'::jsonb,
    ip text NOT NULL DEFAULT '',
    created_at timestamptz NOT NULL DEFAULT now()
);
CREATE INDEX audit_log_created_idx ON audit_log (created_at DESC);
