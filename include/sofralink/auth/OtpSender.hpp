#pragma once

#include <deque>
#include <iostream>
#include <mutex>
#include <string>
#include <vector>

#include "sofralink/auth/Clock.hpp"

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

// Mock driver: keeps the last messages in memory so that the demo "SMS inbox" can show them.
class MockOtpInbox : public OtpSender {
public:
    struct Message {
        std::string phone;
        std::string code;
        UnixTime sentAt;
    };

    explicit MockOtpInbox(OtpSender* next = nullptr, Clock clock = systemNow)
        : next_(next), clock_(std::move(clock)) {}

    void send(const std::string& phone, const std::string& code) override {
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            messages_.push_front({phone, code, clock_()});
            if (messages_.size() > 100) messages_.pop_back();
        }
        if (next_ != nullptr) next_->send(phone, code);
    }

    std::vector<Message> messagesFor(const std::string& phone) const { // newest first, at most 3
        const std::lock_guard<std::mutex> lock(mutex_);
        std::vector<Message> found;
        for (const auto& message : messages_) {
            if (message.phone == phone && found.size() < 3) found.push_back(message);
        }
        return found;
    }

private:
    OtpSender* next_;
    Clock clock_;
    mutable std::mutex mutex_;
    std::deque<Message> messages_;
};

} // namespace sofralink
