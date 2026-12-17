#include "sofralink/db/MigrationRunner.hpp"

#include <cctype>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <stdexcept>

#include <sodium.h>

#include "sofralink/db/Sql.hpp"

namespace sofralink {
namespace {

bool isMigrationName(const std::string& name) {
    if (name.size() < 10 || name[4] != '_' || name.substr(name.size() - 4) != ".sql") return false;
    for (int i = 0; i < 4; ++i) {
        if (!std::isdigit(static_cast<unsigned char>(name[i]))) return false;
    }
    return true;
}

std::string sha256Hex(const std::string& data) {
    unsigned char digest[crypto_hash_sha256_BYTES];
    crypto_hash_sha256(digest, reinterpret_cast<const unsigned char*>(data.data()), data.size());
    char hex[sizeof digest * 2 + 1];
    sodium_bin2hex(hex, sizeof hex, digest, sizeof digest);
    return hex;
}

// version (file name without .sql) -> file content, sorted by name.
std::map<std::string, std::string> readMigrations(const std::string& directory) {
    std::error_code error;
    std::filesystem::directory_iterator entries(directory, error);
    if (error) throw std::runtime_error("Cannot open the migrations directory: " + directory);

    std::map<std::string, std::string> migrations;
    for (const auto& entry : entries) {
        const std::string name = entry.path().filename().string();
        if (!isMigrationName(name)) continue;
        std::ifstream file(entry.path(), std::ios::binary);
        std::ostringstream content;
        content << file.rdbuf();
        if (!file) throw std::runtime_error("Cannot read migration " + name);
        std::string sql = content.str();
        // Same checksum whether git checked the file out with LF or CRLF.
        std::string normalized;
        for (const char c : sql) {
            if (c != '\r') normalized += c;
        }
        migrations.emplace(name.substr(0, name.size() - 4), std::move(normalized));
    }
    if (migrations.empty()) throw std::runtime_error("No migration files in " + directory);
    return migrations;
}

} // namespace

std::vector<std::string> runMigrations(const Database& database, const std::string& directory) {
    const auto migrations = readMigrations(directory);
    const auto connection = database.open();

    // Held until the connection closes, so two servers starting together cannot collide.
    {
        pqxx::nontransaction lock(*connection);
        lock.exec("SELECT pg_advisory_lock(hashtext(current_schema() || ':sofralink-migrations'))");
    }

    std::map<std::string, std::string> applied;
    {
        pqxx::work transaction(*connection);
        transaction.exec("CREATE TABLE IF NOT EXISTS schema_migrations ("
                         "version text PRIMARY KEY, checksum text NOT NULL, "
                         "applied_at timestamptz NOT NULL DEFAULT now())");
        for (const auto& row : transaction.exec("SELECT version, checksum FROM schema_migrations")) {
            applied.emplace(row[0].as<std::string>(), row[1].as<std::string>());
        }
        transaction.commit();
    }

    for (const auto& [version, checksum] : applied) {
        const auto file = migrations.find(version);
        if (file == migrations.end()) {
            throw std::runtime_error("Applied migration " + version + " is missing from " + directory);
        }
        if (sha256Hex(file->second) != checksum) {
            throw std::runtime_error("Applied migration " + version +
                                     " was edited. Add a new migration instead.");
        }
    }

    std::vector<std::string> appliedNow;
    for (const auto& [version, sql] : migrations) {
        if (applied.count(version) != 0) continue;
        try {
            pqxx::work transaction(*connection);
            transaction.exec(sql);
            execSql(transaction, "INSERT INTO schema_migrations (version, checksum) VALUES ($1, $2)",
                    version, sha256Hex(sql));
            transaction.commit();
        } catch (const pqxx::sql_error& error) {
            throw std::runtime_error("Migration " + version + " failed: " + error.what());
        }
        appliedNow.push_back(version);
    }
    return appliedNow;
}

} // namespace sofralink
