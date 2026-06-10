#include <QDebug>
#include <QGuiApplication>
#include <QQmlEngine>
#include <QQuickView>
#include <QUrl>

int main(int argc, char *argv[]) {
    if (argc < 2) {
        qCritical() << "qml-runner: missing QML file argument";
        return 2;
    }

    QGuiApplication app(argc, argv);

    QQuickView view;
    QObject::connect(view.engine(), &QQmlEngine::quit, &app, &QGuiApplication::quit);
    view.setResizeMode(QQuickView::SizeRootObjectToView);
    view.setSource(QUrl::fromLocalFile(QString::fromLocal8Bit(argv[1])));
    if (view.status() == QQuickView::Error) {
        qCritical() << "qml-runner: failed to load QML file" << argv[1];
        return 1;
    }
    view.show();

    return app.exec();
}
