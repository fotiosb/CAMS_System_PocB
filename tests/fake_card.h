#pragma once

#include "testing.h"

#include "cams/apdu.h"
#include "cams/bytes.h"

#include <string_view>
#include <vector>

namespace cams_test {

inline cams::Bytes h(std::string_view hex)
{
    return cams::fromHex(hex);
}

// Scripted transport: each step names the exact APDU expected and the reply (data + SW).
class FakeCard : public cams::Transport {
public:
    struct Step {
        cams::Bytes expect;
        cams::Bytes reply;
    };

    explicit FakeCard(std::vector<Step> steps, bool t0 = false) : steps_(std::move(steps)), t0_(t0) {}

    cams::Bytes transmitRaw(const cams::Bytes& apdu) override
    {
        if (next_ >= steps_.size()) throw Failure{"unexpected extra APDU: " + cams::toHex(apdu, " ")};
        const Step& step = steps_[next_++];
        if (apdu != step.expect) {
            throw Failure{"APDU mismatch at step " + std::to_string(next_) + ": sent [" + cams::toHex(apdu, " ") +
                          "], expected [" + cams::toHex(step.expect, " ") + "]"};
        }
        return step.reply;
    }

    bool isT0() const override { return t0_; }
    bool allConsumed() const { return next_ == steps_.size(); }

private:
    std::vector<Step> steps_;
    std::size_t next_ = 0;
    bool t0_;
};

inline cams::Bytes concat(cams::Bytes a, const cams::Bytes& b)
{
    a.insert(a.end(), b.begin(), b.end());
    return a;
}

// Bytes 0, 1, 2, ... (mod 256) of the given length.
inline cams::Bytes sequence(std::size_t length)
{
    cams::Bytes out(length);
    for (std::size_t i = 0; i < length; ++i) out[i] = static_cast<std::uint8_t>(i & 0xFF);
    return out;
}

} // namespace cams_test
