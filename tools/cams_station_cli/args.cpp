#include "args.h"

namespace station_cli {

Args::Args(const std::vector<std::string>& tokens, const std::set<std::string>& valued,
           const std::set<std::string>& flags)
{
    for (std::size_t i = 0; i < tokens.size(); ++i) {
        const std::string& token = tokens[i];
        if (flags.contains(token)) {
            flags_.insert(token);
        } else if (valued.contains(token)) {
            if (i + 1 >= tokens.size()) throw UsageError("option " + token + " needs a value");
            values_[token] = tokens[++i];
        } else {
            throw UsageError("unexpected argument '" + token + "'");
        }
    }
}

std::optional<std::string> Args::value(const std::string& name) const
{
    const auto it = values_.find(name);
    if (it == values_.end()) return std::nullopt;
    return it->second;
}

bool Args::flag(const std::string& name) const
{
    return flags_.contains(name);
}

} // namespace station_cli
