#include "cams/random.h"

#include "cams/error.h"
#include "cams/ossl.h"

#include <openssl/rand.h>

#include <limits>

namespace cams {

Bytes randomBytes(std::size_t count)
{
    if (count > static_cast<std::size_t>(std::numeric_limits<int>::max())) throw CryptoError("random request too large");
    Bytes out(count);
    if (count != 0 && RAND_bytes(out.data(), static_cast<int>(count)) != 1) {
        throw CryptoError("RAND_bytes failed: " + ossl::takeErrors());
    }
    return out;
}

} // namespace cams
