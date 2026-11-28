#include "Application.h"
#include "../ui/mainwindow/MainWindow.h"

#include <QCommandLineParser>

int main(int argc, char* argv[]) {
    gss::Application app(argc, argv);
    app.initializeSubsystems();

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Half-Life GoldSrc Sprite Studio"));
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addPositionalArgument(QStringLiteral("files"), QStringLiteral("Sprite or image files to open."));
    parser.process(app);

    gss::MainWindow window;
    window.show();

    const QStringList args = parser.positionalArguments();
    if (!args.isEmpty()) {
        window.openFilesFromArgs(args);
    }

    return app.exec();
}
