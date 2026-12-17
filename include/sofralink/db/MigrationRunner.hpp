#pragma once

#include <string>
#include <vector>

#include "sofralink/db/Database.hpp"

namespace sofralink {

// Applies `NNNN_name.sql` files from a directory in order, each in its own transaction, and
// records them in schema_migrations. Returns the versions applied now.
// Throws std::runtime_error if the directory has no migrations, an applied file was edited or
// removed, or a statement fails.
std::vector<std::string> runMigrations(const Database& database, const std::string& directory);

} // namespace sofralink
