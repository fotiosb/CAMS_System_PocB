#pragma once

#include "cams/crypto_root.h"
#include "cams/paths.h"

namespace cams {

bool rootExists(const DataLayout& layout);

// Generates a root, writes root-key.pem and root-cert.pem and copies both to the backup directory.
// Refuses (cams::Error) if either root file exists, unless `force`.
RootCa createRoot(const DataLayout& layout, bool force);

// Loads the root and checks that key and certificate belong together.
// Throws cams::Error "... run rootinit first" if the files are missing.
RootCa loadRoot(const DataLayout& layout);

} // namespace cams
