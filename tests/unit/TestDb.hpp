// Shared by the database tests. Each run works in its own schema that is dropped afterwards.
#pragma once

#include <cstdlib>
#include <iostream>
#include <random>
#include <string>

#include "sofralink/db/Database.hpp"

namespace sofralink::test {

constexpr int kSkipped = 77; // matches SKIP_RETURN_CODE in CMakeLists.txt

inline std::string databaseUrl() {
    const char* url = std::getenv("TEST_DATABASE_URL");
    if (url == nullptr || *url == '\0') {
        std::cout << "TEST_DATABASE_URL not set: skipped.\n";
        std::exit(kSkipped);
    }
    return url;
}

class TempSchema {
public:
    TempSchema() : url_(databaseUrl()), name_("test_" + std::to_string(std::random_device{}())) {
        execute("CREATE SCHEMA " + name_);
    }
    ~TempSchema() {
        try {
            execute("DROP SCHEMA " + name_ + " CASCADE");
        } catch (const std::exception&) {
            std::cerr << "Could not drop test schema " << name_ << "\n";
        }
    }
    const std::string& url() const { return url_; }
    const std::string& name() const { return name_; }

private:
    void execute(const std::string& sql) {
        pqxx::connection connection{url_};
        pqxx::work transaction{connection};
        transaction.exec(sql);
        transaction.commit();
    }

    std::string url_;
    std::string name_;
};

} // namespace sofralink::test
