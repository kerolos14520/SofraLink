#include "sofralink/db/Database.hpp"

namespace sofralink {

Database::Database(std::string url, std::size_t poolSize, std::string schema)
    : url_(std::move(url)), poolSize_(poolSize == 0 ? 1 : poolSize), schema_(std::move(schema)) {}

std::unique_ptr<pqxx::connection> Database::open() const {
    auto connection = std::make_unique<pqxx::connection>(url_);
    pqxx::nontransaction setup(*connection);
    setup.exec("SET client_min_messages TO warning");
    if (!schema_.empty()) {
        setup.exec("SET search_path TO " + setup.quote_name(schema_));
    }
    return connection;
}

std::unique_ptr<pqxx::connection> Database::acquire() {
    std::unique_lock<std::mutex> lock(mutex_);
    released_.wait(lock, [this] { return !idle_.empty() || open_ < poolSize_; });
    if (!idle_.empty()) {
        auto connection = std::move(idle_.back());
        idle_.pop_back();
        return connection;
    }
    ++open_;
    lock.unlock();
    try {
        return open();
    } catch (...) {
        lock.lock();
        --open_;
        released_.notify_one();
        throw;
    }
}

void Database::release(std::unique_ptr<pqxx::connection> connection) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (connection && connection->is_open()) {
            idle_.push_back(std::move(connection));
        } else {
            --open_; // a broken connection is dropped; the next borrower opens a fresh one
        }
    }
    released_.notify_one();
}

} // namespace sofralink
