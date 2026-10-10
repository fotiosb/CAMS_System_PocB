#pragma once

#include "cams/apdu.h"
#include "cams/bytes.h"
#include "cams/error.h"
#include "cams/reader_select.h"

#ifdef _WIN32
#include <windows.h>
#endif
#include <winscard.h>

#include <string>
#include <vector>

namespace cams::pcsc {

// "0x80100069 (card removed)"
std::string errorText(LONG rc);

// A PC/SC call failed; carries its return code.
class PcscError : public Error {
public:
    PcscError(const std::string& message, LONG rc) : Error(message), rc_(rc) {}
    LONG rc() const noexcept { return rc_; }

private:
    LONG rc_;
};

class Context {
public:
    Context();
    ~Context();
    Context(const Context&) = delete;
    Context& operator=(const Context&) = delete;

    std::vector<ReaderInfo> listReaders() const;
    SCARDCONTEXT handle() const noexcept { return handle_; }

private:
    SCARDCONTEXT handle_ = 0;
};

// A shared connection (T=0 or T=1) to the card in one reader.
class Card : public Transport {
public:
    Card(const Context& context, const std::string& reader);
    ~Card() override;
    Card(const Card&) = delete;
    Card& operator=(const Card&) = delete;

    Bytes transmitRaw(const Bytes& apdu) override;
    bool isT0() const override { return protocol_ == SCARD_PROTOCOL_T0; }

    const std::string& reader() const noexcept { return reader_; }
    std::string protocolName() const;
    Bytes atr() const;
    SCARDHANDLE handle() const noexcept { return handle_; }

private:
    std::string reader_;
    SCARDHANDLE handle_ = 0;
    DWORD protocol_ = 0;
};

// SCardBeginTransaction, and SCardEndTransaction(SCARD_LEAVE_CARD) on destruction.
class Transaction {
public:
    explicit Transaction(Card& card);
    ~Transaction();
    Transaction(const Transaction&) = delete;
    Transaction& operator=(const Transaction&) = delete;

private:
    SCARDHANDLE handle_;
};

} // namespace cams::pcsc
