#include "main_window.h"

#include "cams/log.h"
#include "cams/paths.h"

#include <QApplication>

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("CAMS Data Center"));

    cams::Logger logger(cams::paths::logFile());
    datacenter::MainWindow window(logger);
    window.show();
    const int code = QApplication::exec();
    logger.info("datacenter", "window closed");
    return code;
}
