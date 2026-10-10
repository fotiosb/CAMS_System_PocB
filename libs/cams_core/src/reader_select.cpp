#include "cams/reader_select.h"

#include "cams/bytes.h"
#include "cams/error.h"

namespace cams {

namespace {

std::string joinNames(const std::vector<const ReaderInfo*>& readers)
{
    std::string out;
    for (const ReaderInfo* r : readers) {
        if (!out.empty()) out += "; ";
        out += r->name;
    }
    return out;
}

} // namespace

std::string selectReader(const std::vector<ReaderInfo>& readers, const std::optional<std::string>& filter)
{
    const std::string name = findReader(readers, filter);
    for (const ReaderInfo& r : readers) {
        if (r.name == name && !r.cardPresent) throw Error("no card in reader '" + name + "'");
    }
    return name;
}

std::string findReader(const std::vector<ReaderInfo>& readers, const std::optional<std::string>& filter)
{
    if (readers.empty()) throw Error("no smart card readers found");

    std::vector<const ReaderInfo*> all;
    for (const ReaderInfo& r : readers) all.push_back(&r);

    if (filter) {
        const std::string needle = toLowerAscii(*filter);
        std::vector<const ReaderInfo*> matches;
        for (const ReaderInfo& r : readers) {
            if (toLowerAscii(r.name).find(needle) != std::string::npos) matches.push_back(&r);
        }
        if (matches.empty()) throw Error("no reader matches '" + *filter + "' (readers: " + joinNames(all) + ")");
        if (matches.size() > 1) throw Error("'" + *filter + "' matches more than one reader: " + joinNames(matches));
        return matches.front()->name;
    }

    std::vector<const ReaderInfo*> withCard;
    for (const ReaderInfo& r : readers) {
        if (r.cardPresent) withCard.push_back(&r);
    }
    if (withCard.empty()) throw Error("no card present in any reader (readers: " + joinNames(all) + ")");
    if (withCard.size() > 1) {
        throw Error("cards present in more than one reader, use --reader: " + joinNames(withCard));
    }
    return withCard.front()->name;
}

} // namespace cams
