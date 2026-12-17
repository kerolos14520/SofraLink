#pragma once

#include <string>
#include <utility>

#include <pqxx/pqxx>

namespace sofralink {

// Runs one parameterized statement. Values travel separately from the SQL text ($1, $2, ...).
// Bridges libpqxx 7.8 (Ubuntu 24.04, exec_params) and 7.10+ (exec with params).
template <typename... Args>
pqxx::result execSql(pqxx::transaction_base& transaction, const std::string& sql, Args&&... args) {
#if PQXX_VERSION_MAJOR > 7 || (PQXX_VERSION_MAJOR == 7 && PQXX_VERSION_MINOR >= 10)
    return transaction.exec(pqxx::zview{sql}, pqxx::params{std::forward<Args>(args)...});
#else
    return transaction.exec_params(pqxx::zview{sql}, std::forward<Args>(args)...);
#endif
}

} // namespace sofralink
