#include "testing.h"

#include "cams/error.h"
#include "cams/reader_select.h"

namespace cams_test {

namespace {

const std::string kOmnikey = "HID Global OMNIKEY 3x21 Smart Card Reader 0";
const std::string kLenovo = "Lenovo USB Smartcard Keyboard 0";

} // namespace

void addReaderSelectTests(Runner& runner)
{
    runner.add("readers: --reader is a case-insensitive substring matching exactly one reader", [] {
        const std::vector<cams::ReaderInfo> readers = {{kOmnikey, true}, {kLenovo, true}};
        CHECK_EQ(cams::selectReader(readers, std::string("OMNIKEY")), kOmnikey);
        CHECK_EQ(cams::selectReader(readers, std::string("omnikey")), kOmnikey);
        CHECK_EQ(cams::selectReader(readers, std::string("lenovo")), kLenovo);
        CHECK_EQ(cams::selectReader(readers, std::string("smart card")), kOmnikey);
        CHECK_THROWS(cams::selectReader(readers, std::string(" 0")), cams::Error);
        CHECK_THROWS(cams::selectReader(readers, std::string("gemalto")), cams::Error);
    });

    runner.add("readers: matched reader must hold a card", [] {
        const std::vector<cams::ReaderInfo> readers = {{kOmnikey, false}, {kLenovo, true}};
        CHECK_THROWS(cams::selectReader(readers, std::string("OMNIKEY")), cams::Error);
    });

    runner.add("readers: without --reader, the single reader holding a card", [] {
        CHECK_EQ(cams::selectReader({{kOmnikey, true}, {kLenovo, false}}, std::nullopt), kOmnikey);
        CHECK_EQ(cams::selectReader({{kOmnikey, false}, {kLenovo, true}}, std::nullopt), kLenovo);
        CHECK_THROWS(cams::selectReader({{kOmnikey, true}, {kLenovo, true}}, std::nullopt), cams::Error);
        CHECK_THROWS(cams::selectReader({{kOmnikey, false}, {kLenovo, false}}, std::nullopt), cams::Error);
        CHECK_THROWS(cams::selectReader({}, std::nullopt), cams::Error);
    });
}

} // namespace cams_test
