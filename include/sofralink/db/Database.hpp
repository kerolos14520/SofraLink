#pragma once

#include <condition_variable>
#include <cstddef>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include <pqxx/pqxx>

namespace sofralink {

// Thread-safe PostgreSQL connection pool. pqxx::connection is not thread-safe and the HTTP
// server handles requests on several threads, so each transaction borrows its own connection.
class Database {
public:
    // `schema` (optional) becomes the search_path of every connection; tests use it for isolation.
    explicit Database(std::string url, std::size_t poolSize = 8, std::string schema = "");
    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    // Opens a new connection outside the pool. Throws on failure.
    std::unique_ptr<pqxx::connection> open() const;

    // Runs `body(pqxx::work&)` in one transaction: committed on return, rolled back on throw.
    template <typename Body>
    auto withTransaction(Body&& body) {
        Lease lease(*this);
        pqxx::work transaction(lease.connection());
        if constexpr (std::is_void_v<decltype(body(transaction))>) {
            body(transaction);
            transaction.commit();
        } else {
            auto result = body(transaction);
            transaction.commit();
            return result;
        }
    }

private:
    class Lease {
    public:
        explicit Lease(Database& database) : database_(database), connection_(database.acquire()) {}
        ~Lease() { database_.release(std::move(connection_)); }
        Lease(const Lease&) = delete;
        Lease& operator=(const Lease&) = delete;
        pqxx::connection& connection() { return *connection_; }

    private:
        Database& database_;
        std::unique_ptr<pqxx::connection> connection_;
    };

    std::unique_ptr<pqxx::connection> acquire();
    void release(std::unique_ptr<pqxx::connection> connection);

    const std::string url_;
    const std::size_t poolSize_;
    const std::string schema_;
    std::mutex mutex_;
    std::condition_variable released_;
    std::vector<std::unique_ptr<pqxx::connection>> idle_;
    std::size_t open_ = 0; // connections that exist, idle or borrowed
};

} // namespace sofralink
