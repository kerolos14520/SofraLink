#include <cassert>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>

#include "TestDb.hpp"
#include "sofralink/db/MigrationRunner.hpp"

using namespace sofralink;
namespace fs = std::filesystem;

namespace {

void write(const fs::path& file, const std::string& sql) { std::ofstream(file) << sql; }

bool fails(const Database& database, const std::string& directory, const std::string& expected) {
    try {
        runMigrations(database, directory);
    } catch (const std::runtime_error& error) {
        return std::string(error.what()).find(expected) != std::string::npos;
    }
    return false;
}

int count(Database& database, const std::string& sql) {
    return database.withTransaction([&](pqxx::work& tx) { return tx.query_value<int>(sql); });
}

} // namespace

int main() {
    const test::TempSchema schema;
    Database database(schema.url(), 2, schema.name());

    const fs::path directory = fs::temp_directory_path() / schema.name();
    fs::create_directories(directory);
    const std::string path = directory.string();
    assert(fails(database, path, "No migration files"));

    write(directory / "0001_first.sql", "CREATE TABLE a (id int); INSERT INTO a VALUES (1);");
    write(directory / "notes.sql", "this is not a migration");
    assert(runMigrations(database, path).size() == 1);
    assert(runMigrations(database, path).empty()); // idempotent
    assert(count(database, "SELECT count(*) FROM a") == 1);

    write(directory / "0002_second.sql", "INSERT INTO a VALUES (2);");
    const auto applied = runMigrations(database, path);
    assert(applied.size() == 1 && applied[0] == "0002_second");

    // A failing file is rolled back completely and not recorded.
    write(directory / "0003_broken.sql", "INSERT INTO a VALUES (3); SELECT * FROM missing_table;");
    assert(fails(database, path, "0003_broken"));
    assert(count(database, "SELECT count(*) FROM a") == 2);
    assert(count(database, "SELECT count(*) FROM schema_migrations") == 2);
    fs::remove(directory / "0003_broken.sql");

    write(directory / "0001_first.sql", "CREATE TABLE a (id bigint);");
    assert(fails(database, path, "was edited"));
    fs::remove(directory / "0001_first.sql");
    assert(fails(database, path, "is missing"));

    // A transaction that throws is rolled back and the connection stays usable.
    try {
        database.withTransaction([](pqxx::work& tx) {
            tx.exec("INSERT INTO a VALUES (9)");
            throw std::runtime_error("abort");
        });
    } catch (const std::runtime_error&) {
    }
    assert(count(database, "SELECT count(*) FROM a") == 2);

    fs::remove_all(directory);

    // The project's real migrations apply to an empty schema.
    const test::TempSchema empty;
    Database real(empty.url(), 1, empty.name());
    assert(!runMigrations(real, std::string(SOFRALINK_SOURCE_DIR) + "/db/migrations").empty());
    assert(count(real, "SELECT count(*) FROM governorates") == 27);
    return 0;
}
