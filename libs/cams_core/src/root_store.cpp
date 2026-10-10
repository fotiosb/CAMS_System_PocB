#include "cams/root_store.h"

#include "cams/error.h"
#include "cams/file_io.h"
#include "cams/pem.h"
#include "cams/text.h"

namespace cams {

bool rootExists(const DataLayout& layout)
{
    return std::filesystem::exists(layout.rootKeyFile()) || std::filesystem::exists(layout.rootCertFile());
}

RootStatus rootStatus(const DataLayout& layout)
{
    RootStatus status;
    status.present = rootExists(layout);
    if (!status.present) return status;
    try {
        const RootCa root = loadRoot(layout);
        status.certificate = summarizeCertificate(root.cert.get());
    } catch (const Error& e) {
        status.problem = e.what();
    }
    return status;
}

RootCa createRoot(const DataLayout& layout, bool force)
{
    if (!force && rootExists(layout)) {
        throw Error("a root already exists in " + pathText(layout.rootDir) + "; use --force to replace it");
    }
    layout.ensureDirectories();

    RootCa root = generateRoot();
    const std::string keyPem = privateKeyToPem(root.key.get());
    const std::string certPem = certificateToPem(root.cert.get());
    writeFile(layout.rootKeyFile(), keyPem);
    writeFile(layout.rootCertFile(), certPem);
    writeFile(layout.backupRootKeyFile(), keyPem);
    writeFile(layout.backupRootCertFile(), certPem);
    return root;
}

ossl::X509Ptr loadRootCertificate(const DataLayout& layout)
{
    if (!std::filesystem::exists(layout.rootCertFile())) {
        throw Error("no root certificate in " + pathText(layout.rootDir) + ": run rootinit first");
    }
    return certificateFromPem(readFile(layout.rootCertFile()));
}

RootCa loadRoot(const DataLayout& layout)
{
    if (!std::filesystem::exists(layout.rootKeyFile()) || !std::filesystem::exists(layout.rootCertFile())) {
        throw Error("no root in " + pathText(layout.rootDir) + ": run rootinit first");
    }
    RootCa root{privateKeyFromPem(readFile(layout.rootKeyFile())), certificateFromPem(readFile(layout.rootCertFile()))};
    if (X509_check_private_key(root.cert.get(), root.key.get()) != 1) {
        ossl::takeErrors();
        throw CryptoError("root-key.pem does not match root-cert.pem");
    }
    return root;
}

} // namespace cams
