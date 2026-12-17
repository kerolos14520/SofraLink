#pragma once

#include <cstddef>
#include <string>

namespace sofralink {

// Argon2id cost. The defaults take roughly 250 ms; tests pass minimal().
struct PasswordCost {
    unsigned long long opsLimit = 7;
    std::size_t memLimit = 64 * 1024 * 1024;
    static PasswordCost minimal();
};

class PasswordHasher {
public:
    explicit PasswordHasher(PasswordCost cost = {});

    std::string hash(const std::string& password) const; // salted, self-describing string
    bool verify(const std::string& hash, const std::string& password) const;
    bool needsRehash(const std::string& hash) const;

private:
    PasswordCost cost_;
};

} // namespace sofralink
