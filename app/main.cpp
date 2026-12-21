#include <QApplication>
#include <QMainWindow>
#include <QLabel>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QMainWindow w;
    w.setWindowTitle(QStringLiteral("TS6-Admin"));
    w.setCentralWidget(new QLabel(QStringLiteral("Phase 1 — Query-Kern"), &w));
    w.resize(900, 600);
    w.show();
    return app.exec();
}
