#include <QApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QThread>
#include <QQuickImageProvider>

#include "ros_bridge.hpp"

class RosThread : public QThread {
public:
  RosThread(RosBridge* bridge, int argc, char** argv)
    : bridge_(bridge), argc_(argc), argv_(argv) {}

  void run() override {
    bridge_->startRos(argc_, argv_);
  }

private:
  RosBridge* bridge_;
  int argc_;
  char** argv_;
};

// ✅ Image provider: QML -> image://ros/<key>
class RosImageProvider : public QQuickImageProvider {
public:
  explicit RosImageProvider(const RosBridge* bridge)
    : QQuickImageProvider(QQuickImageProvider::Image), bridge_(bridge) {}

 QImage requestImage(const QString& id, QSize* size, const QSize& requestedSize) override
{
  Q_UNUSED(requestedSize);

  const QString key = id.section('?', 0, 0);

  QImage img;
  if (key == "kinect_rgb") {
    img = bridge_->currentKinectRgb();
  } else if (key == "monitor_rgb") {
    img = bridge_->currentMonitorRgb();
  }

  if (img.isNull()) {
    QImage ph(640, 480, QImage::Format_RGB32);
    ph.fill(Qt::black);
    if (size) *size = ph.size();
    return ph;
  }

  // ✅ fără scaled() aici (max FPS)
  if (size) *size = img.size();
  return img;
}

private:
  const RosBridge* bridge_;
};

int main(int argc, char** argv)
{
  QApplication app(argc, argv);

  RosBridge bridge;
  RosThread rosThread(&bridge, argc, argv);
  rosThread.start();

  QQmlApplicationEngine engine;
  engine.rootContext()->setContextProperty("rosBridge", &bridge);

  // ✅ register provider
  engine.addImageProvider("ros", new RosImageProvider(&bridge));

  engine.load(QUrl(QStringLiteral("qrc:/qml/Main.qml")));
  if (engine.rootObjects().isEmpty())
    return 1;

  const int ret = app.exec();

  bridge.stopLaunch();
  bridge.requestRosStop();
  rosThread.quit();
  rosThread.wait(1500);

  return ret;
}