#include <QApplication>
#include <QFile>
#include <QLabel>
#include <QMainWindow>
#include <QVBoxLayout>
#include <QWidget>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);

    QFile qss(":/theme.qss");
    if (qss.open(QIODevice::ReadOnly | QIODevice::Text)) {
        app.setStyleSheet(QString::fromUtf8(qss.readAll()));
    }

    QMainWindow window;
    window.setWindowTitle("公共资源预约与信用管控");
    window.resize(880, 560);

    auto* central = new QWidget(&window);
    central->setObjectName("CentralPage");
    auto* layout = new QVBoxLayout(central);
    layout->addWidget(new QLabel("工程骨架已就绪", central));
    window.setCentralWidget(central);
    window.show();

    return app.exec();
}
