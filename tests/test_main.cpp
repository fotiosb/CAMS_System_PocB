#include "testing.h"

#include <QCoreApplication>

namespace cams_test {
void addTlvTests(Runner& runner);
void addApduTests(Runner& runner);
void addPivTests(Runner& runner);
void addReaderSelectTests(Runner& runner);
void addPivOpsTests(Runner& runner);
void addCryptoTests(Runner& runner);
void addRecordsTests(Runner& runner);
void addStatusTests(Runner& runner);
void addProtoTests(Runner& runner);
void addVerifierTests(Runner& runner);
void addLoopbackTests(Runner& runner);
void addStationTextTests(Runner& runner);
void addStationSessionTests(Runner& runner);
} // namespace cams_test

int main(int argc, char* argv[])
{
    // Qt networking (verifier server, station client) needs an application object.
    const QCoreApplication app(argc, argv);
    cams_test::Runner runner;
    cams_test::addTlvTests(runner);
    cams_test::addApduTests(runner);
    cams_test::addPivTests(runner);
    cams_test::addReaderSelectTests(runner);
    cams_test::addPivOpsTests(runner);
    cams_test::addCryptoTests(runner);
    cams_test::addRecordsTests(runner);
    cams_test::addStatusTests(runner);
    cams_test::addProtoTests(runner);
    cams_test::addVerifierTests(runner);
    cams_test::addLoopbackTests(runner);
    cams_test::addStationTextTests(runner);
    cams_test::addStationSessionTests(runner);
    return runner.run();
}
