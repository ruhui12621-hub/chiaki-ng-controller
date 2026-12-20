// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
#include <QGuiApplication>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QDebug>
#include <memory>

int main(int argc, char **argv)
{
    qputenv("QT_QUICK_CONTROLS_STYLE", "Material");
    QGuiApplication app(argc, argv);
    QQmlEngine engine;
    engine.setImportPathList({QCoreApplication::applicationDirPath() + "/qml",
                              "qrc:/qt-project.org/imports", "qrc:/qt/qml"});
    QQmlComponent component(&engine);
    component.setData(R"(
        import QtQuick
        import QtQuick.Controls
        import QtQuick.Controls.Material
        import QtQuick.Layouts
        import QtQuick.Dialogs
        ColumnLayout {
            Material.theme: Material.Dark
            Button { text: "Connect" }
            Slider {}
            Switch {}
            ComboBox { model: ["Xbox", "DualSense"] }
            TextField {}
            FileDialog {}
        }
    )", QUrl());
    std::unique_ptr<QObject> controls(component.create());
    if (!controls)
        qCritical().noquote() << component.errorString();
    return controls ? 0 : 1;
}
