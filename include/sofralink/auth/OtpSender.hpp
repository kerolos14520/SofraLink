#pragma once

#include <iostream>
#include <string>

#include "sofralink/security/Phone.hpp"

namespace sofralink {

class OtpSender {
public:
    virtual ~OtpSender() = default;
    virtual void send(const std::string& phone, const std::string& code) = 0;
};

// Stand-in for the SMS module (Phase 4). It prints the code, so it is only used with
// SMS_DRIVER=mock.
class ConsoleOtpSender : public OtpSender {
public:
    void send(const std::string& phone, const std::string& code) override {
        std::cout << "[MOCK SMS] to " << maskPhone(phone) << ": code " << code << std::endl;
    }
};

} // namespace sofralink
