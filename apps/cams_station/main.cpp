#include "main_window.h"

#include "cams/log.h"
#include "cams/paths.h"

#include <QApplication>

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("CAMS Clinician Login"));

    cams::Logger logger(cams::paths::stationLogFile());
    int code = 0;
    {
        station::MainWindow window(logger);
        window.show();
        code = QApplication::exec();
    }
    logger.info("station", "window closed");
    return code;
}
