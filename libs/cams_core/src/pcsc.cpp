#include "cams/pcsc.h"

#include "cams/error.h"
#include "cams/text.h"

#include <cwchar>
#include <format>

namespace cams::pcsc {

namespace {

// Large enough for any short-APDU response (256 data bytes + SW).
constexpr DWORD kReceiveBufferSize = 512;

const char* errorName(LONG rc)
{
    switch (rc) {
    case SCARD_E_NO_SMARTCARD: return "no card in reader";
    case SCARD_W_REMOVED_CARD: return "card removed";
    case SCARD_W_RESET_CARD: return "card was reset";
    case SCARD_W_UNPOWERED_CARD: return "card unpowered";
    case SCARD_W_UNRESPONSIVE_CARD: return "card unresponsive";
    case SCARD_E_SHARING_VIOLATION: return "reader in use by another application";
    case SCARD_E_NO_READERS_AVAILABLE: return "no readers available";
    case SCARD_E_UNKNOWN_READER: return "unknown reader";
    case SCARD_E_READER_UNAVAILABLE: return "reader unavailable";
    case SCARD_E_NO_SERVICE: return "smart card service not running";
    case SCARD_E_SERVICE_STOPPED: return "smart card service stopped";
    case SCARD_E_TIMEOUT: return "timeout";
    case SCARD_E_PROTO_MISMATCH: return "protocol mismatch";
    case SCARD_E_NOT_TRANSACTED: return "not transacted";
    case SCARD_E_INSUFFICIENT_BUFFER: return "insufficient buffer";
    case SCARD_E_INVALID_HANDLE: return "invalid handle";
    case SCARD_E_INVALID_PARAMETER: return "invalid parameter";
    case SCARD_F_COMM_ERROR: return "communication error";
    default: return "PC/SC error";
    }
}

void check(LONG rc, const char* function)
{
    if (rc != SCARD_S_SUCCESS) throw PcscError(std::format("{} failed: {}", function, errorText(rc)), rc);
}

} // namespace

std::string errorText(LONG rc)
{
    return std::format("0x{:08X} ({})", static_cast<std::uint32_t>(rc), errorName(rc));
}

Context::Context()
{
    check(SCardEstablishContext(SCARD_SCOPE_USER, nullptr, nullptr, &handle_), "SCardEstablishContext");
}

Context::~Context()
{
    SCardReleaseContext(handle_);
}

std::vector<ReaderInfo> Context::listReaders() const
{
    DWORD length = 0;
    LONG rc = SCardListReadersW(handle_, nullptr, nullptr, &length);
    if (rc == SCARD_E_NO_READERS_AVAILABLE) return {};
    check(rc, "SCardListReaders");

    std::wstring buffer(length, L'\0');
    rc = SCardListReadersW(handle_, nullptr, buffer.data(), &length);
    if (rc == SCARD_E_NO_READERS_AVAILABLE) return {};
    check(rc, "SCardListReaders");

    // Multi-string: names separated by NUL, terminated by an empty name.
    std::vector<std::wstring> names;
    for (std::size_t pos = 0; pos < buffer.size() && buffer[pos] != L'\0';) {
        const std::wstring name(buffer.data() + pos);
        pos += name.size() + 1;
        names.push_back(name);
    }
    if (names.empty()) return {};

    std::vector<SCARD_READERSTATEW> states(names.size());
    for (std::size_t i = 0; i < names.size(); ++i) {
        states[i].szReader = names[i].c_str();
        states[i].dwCurrentState = SCARD_STATE_UNAWARE;
    }
    rc = SCardGetStatusChangeW(handle_, 0, states.data(), static_cast<DWORD>(states.size()));
    if (rc != SCARD_E_TIMEOUT) check(rc, "SCardGetStatusChange");

    std::vector<ReaderInfo> readers;
    for (std::size_t i = 0; i < names.size(); ++i) {
        readers.push_back({toUtf8(names[i]), (states[i].dwEventState & SCARD_STATE_PRESENT) != 0});
    }
    return readers;
}

Card::Card(const Context& context, const std::string& reader) : reader_(reader)
{
    const std::wstring wideReader = toWide(reader);
    check(SCardConnectW(context.handle(), wideReader.c_str(), SCARD_SHARE_SHARED,
                        SCARD_PROTOCOL_T0 | SCARD_PROTOCOL_T1, &handle_, &protocol_),
          "SCardConnect");
}

Card::~Card()
{
    SCardDisconnect(handle_, SCARD_LEAVE_CARD);
}

Bytes Card::transmitRaw(const Bytes& apdu)
{
    const SCARD_IO_REQUEST* pci = isT0() ? SCARD_PCI_T0 : SCARD_PCI_T1;
    Bytes response(kReceiveBufferSize);
    DWORD received = kReceiveBufferSize;
    check(SCardTransmit(handle_, pci, apdu.data(), static_cast<DWORD>(apdu.size()), nullptr, response.data(),
                        &received),
          "SCardTransmit");
    response.resize(received);
    return response;
}

std::string Card::protocolName() const
{
    if (protocol_ == SCARD_PROTOCOL_T0) return "T=0";
    if (protocol_ == SCARD_PROTOCOL_T1) return "T=1";
    return std::format("0x{:X}", protocol_);
}

Bytes Card::atr() const
{
    DWORD readerLength = 0;
    DWORD state = 0;
    DWORD protocol = 0;
    Bytes atr(SCARD_ATR_LENGTH + 3);
    DWORD atrLength = static_cast<DWORD>(atr.size());
    check(SCardStatusW(handle_, nullptr, &readerLength, &state, &protocol, atr.data(), &atrLength), "SCardStatus");
    atr.resize(atrLength);
    return atr;
}

Transaction::Transaction(Card& card) : handle_(card.handle())
{
    check(SCardBeginTransaction(handle_), "SCardBeginTransaction");
}

Transaction::~Transaction()
{
    SCardEndTransaction(handle_, SCARD_LEAVE_CARD);
}

} // namespace cams::pcsc
