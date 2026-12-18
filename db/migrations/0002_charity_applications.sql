-- What a charity account declared at sign-up, kept until an admin links it to a charity (Phase 3).

CREATE TABLE charity_applications (
    user_id bigint PRIMARY KEY REFERENCES users (id) ON DELETE CASCADE,
    charity_name text NOT NULL,
    website text NOT NULL,
    governorate_id smallint NOT NULL REFERENCES governorates (id),
    city text NOT NULL,
    created_at timestamptz NOT NULL DEFAULT now()
);
