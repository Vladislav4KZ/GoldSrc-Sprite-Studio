#pragma once

#include <QApplication>

namespace gss {

class Application : public QApplication {
    Q_OBJECT
public:
    Application(int& argc, char** argv);
    void initializeSubsystems();
};

} // namespace gss
