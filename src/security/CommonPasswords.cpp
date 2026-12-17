#include "sofralink/security/CommonPasswords.hpp"

#include <algorithm>
#include <cctype>
#include <string_view>

namespace sofralink {
namespace {

constexpr std::string_view kPasswords[] = {
#include "CommonPasswordList.inc"
};

} // namespace

bool isCommonPassword(const std::string& password) {
    std::string lower = password;
    for (char& c : lower) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return std::binary_search(std::begin(kPasswords), std::end(kPasswords), std::string_view(lower));
}

} // namespace sofralink
