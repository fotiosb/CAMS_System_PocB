#include "testing.h"

namespace cams_test {
void addTlvTests(Runner& runner);
void addApduTests(Runner& runner);
void addPivTests(Runner& runner);
void addReaderSelectTests(Runner& runner);
void addPivOpsTests(Runner& runner);
void addCryptoTests(Runner& runner);
void addRecordsTests(Runner& runner);
void addStatusTests(Runner& runner);
} // namespace cams_test

int main()
{
    cams_test::Runner runner;
    cams_test::addTlvTests(runner);
    cams_test::addApduTests(runner);
    cams_test::addPivTests(runner);
    cams_test::addReaderSelectTests(runner);
    cams_test::addPivOpsTests(runner);
    cams_test::addCryptoTests(runner);
    cams_test::addRecordsTests(runner);
    cams_test::addStatusTests(runner);
    return runner.run();
}
