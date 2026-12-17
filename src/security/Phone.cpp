#include "sofralink/security/Phone.hpp"

namespace sofralink {

std::optional<std::string> normalizeEgyptianMobile(const std::string& input) {
    if (input.size() > 64) return std::nullopt;
    std::string digits;
    for (std::size_t i = 0; i < input.size(); ++i) {
        const auto c = static_cast<unsigned char>(input[i]);
        const auto next = i + 1 < input.size() ? static_cast<unsigned char>(input[i + 1]) : 0;
        if (c >= '0' && c <= '9') {
            digits += static_cast<char>(c);
        } else if (c == 0xD9 && next >= 0xA0 && next <= 0xA9) { // U+0660..U+0669
            digits += static_cast<char>('0' + (next - 0xA0));
            ++i;
        } else if (c == 0xDB && next >= 0xB0 && next <= 0xB9) { // U+06F0..U+06F9
            digits += static_cast<char>('0' + (next - 0xB0));
            ++i;
        } else if (c == '+' && digits.empty()) {
            continue;
        } else if (c != ' ' && c != '-' && c != '(' && c != ')') {
            return std::nullopt;
        }
    }
    if (digits.rfind("0020", 0) == 0) digits.erase(0, 4);
    else if (digits.size() == 12 && digits.rfind("20", 0) == 0) digits.erase(0, 2);
    else if (digits.size() == 11 && digits[0] == '0') digits.erase(0, 1);
    else return std::nullopt;

    // Mobile prefixes: 010, 011, 012, 015.
    if (digits.size() != 10 || digits[0] != '1' || std::string("0125").find(digits[1]) == std::string::npos) {
        return std::nullopt;
    }
    return "+20" + digits;
}

std::string maskPhone(const std::string& e164) {
    if (e164.size() != 13) return "•••";
    return "+20 " + e164.substr(3, 2) + "•••••" + e164.substr(10);
}

} // namespace sofralink
