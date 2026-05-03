#include "ros_bridge.hpp"

#include <QMetaObject>
#include <QDir>
#include <QFileInfoList>
#include <QVariantMap>
#include <QFile>
#include <QTextStream>
#include <QCryptographicHash>

#include <signal.h>
#include <unistd.h>

#include <chrono>
#include <thread>

// Includem tipurile de mesaje ROS
#include <std_msgs/msg/float32.hpp>
#include <geometry_msgs/msg/vector3.hpp>
#include <std_msgs/msg/int32.hpp>
#include <std_msgs/msg/bool.hpp>

// -------------------- ctor --------------------

RosBridge::RosBridge(QObject* parent) : QObject(parent)
{
    recent_.append(QString("GUI started"));
    launchLog_.append(QString("Launch log ready."));
    refreshUsers();
    sensorsProc_ = new QProcess(this);
    const QString cmd = "source ~/ros2_ws/install/setup.bash && ros2 run sensors_pkg sensors_node";
    sensorsProc_->start("bash", QStringList() << "-lc" << cmd);
}

// -------------------- QImage getter for provider --------------------

QImage RosBridge::currentKinectRgb() const
{
    std::lock_guard<std::mutex> lk(frame_mtx_);
    return kinect_rgb_.copy();
}

QImage RosBridge::currentMonitorRgb() const
{
    std::lock_guard<std::mutex> lk(monitor_mtx_);
    return monitor_rgb_.copy();
}

// -------------------- helpers (PIN) --------------------

QString RosBridge::datasetRoot() const
{
    return QDir::homePath() + "/ros2_ws/dataset";
}

QString RosBridge::computePinHash(const QString& name, const QString& pin) const
{
    const QString payload = pin.trimmed() + ":" + name.trimmed().toLower();
    const QByteArray h = QCryptographicHash::hash(payload.toUtf8(), QCryptographicHash::Sha256);
    return QString::fromLatin1(h.toHex());
}

QString RosBridge::findAdminFolderForName(const QString& name) const
{
    const QString ds = datasetRoot();
    QDir dir(ds);
    if (!dir.exists()) return QString();

    const QString wanted = name.trimmed().toLower();
    dir.setFilter(QDir::Dirs | QDir::NoDotAndDotDot);
    const QFileInfoList dirs = dir.entryInfoList();

    for (const QFileInfo& info : dirs) {
        const QString folder = info.fileName();
        if (!folder.startsWith("admin_", Qt::CaseInsensitive)) continue;

        const QString suffix = folder.mid(QString("admin_").size()).toLower();
        if (suffix == wanted) return folder;
    }
    return QString();
}

bool RosBridge::writeAdminPinFile(const QString& folderName, const QString& name, const QString& pin, QString* err)
{
    const QString absFolder = datasetRoot() + "/" + folderName;
    QDir d(absFolder);
    if (!d.exists()) {
        if (err) *err = "Folder not found: " + absFolder;
        return false;
    }

    const QString hash = computePinHash(name, pin);
    const QString path = absFolder + "/pin.sha256";

    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
        if (err) *err = "Cannot write pin file: " + path;
        return false;
    }

    QTextStream out(&f);
    out << hash << "\n";
    f.close();
    return true;
}

bool RosBridge::readAdminPinFileAndCheck(const QString& folderName, const QString& name, const QString& pin, QString* err)
{
    const QString path = datasetRoot() + "/" + folderName + "/pin.sha256";

    QFile f(path);
    if (!f.exists()) {
        if (err) *err = "No pin set for this admin (missing pin.sha256)";
        return false;
    }
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (err) *err = "Cannot read pin file";
        return false;
    }

    const QString saved = QString::fromUtf8(f.readAll()).trimmed();
    f.close();

    const QString expected = computePinHash(name, pin);

    if (saved == expected) return true;
    if (err) *err = "Wrong PIN";
    return false;
}

// -------------------- face node online flag --------------------

void RosBridge::setFaceNodeOnline(bool online)
{
    if (faceNodeOnline_ == online) return;
    faceNodeOnline_ = online;
    QMetaObject::invokeMethod(this, [this]() {
        emit faceNodeOnlineChanged();
    }, Qt::QueuedConnection);
}

// -------------------- ROS thread start/stop --------------------

void RosBridge::startRos(int argc, char** argv)
{
    stopRos_.store(false);

    rclcpp::init(argc, argv);
    node_ = std::make_shared<rclcpp::Node>("qt_admin_gui");

    sub_ = node_->create_subscription<face_verification_msgs::msg::RecognitionResult>(
        "/face_recognition/result",
        rclcpp::QoS(10),
        std::bind(&RosBridge::onResult, this, std::placeholders::_1)
    );

    kinect_rgb_sub_ = node_->create_subscription<sensor_msgs::msg::Image>(
        "/kinect/rgb/image_raw",
        rclcpp::SensorDataQoS(),
        std::bind(&RosBridge::onKinectRgb, this, std::placeholders::_1)
    );

    monitor_rgb_sub_ = node_->create_subscription<sensor_msgs::msg::Image>(
        "/monitor/rgb/image_raw",
        rclcpp::SensorDataQoS(),
        std::bind(&RosBridge::onMonitorRgb, this, std::placeholders::_1)
    );

    // ✅ Nou: Subscripție pentru unghiul feței
    face_pose_sub_ = node_->create_subscription<geometry_msgs::msg::Vector3>(
        "/face/pose",
        10,
        [this](const geometry_msgs::msg::Vector3::SharedPtr msg) {
            this->processEnrollmentLogic(msg->y);
        }
    );

    enroll_status_sub_ = node_->create_subscription<face_verification_msgs::msg::EnrollStatus>(
        "/face_recognition/enroll_status",
        10,
        std::bind(&RosBridge::onEnrollStatus, this, std::placeholders::_1)
    );

    temp_sub_ = node_->create_subscription<std_msgs::msg::Float32>(
        "/sensor/temperature",
        10,
        std::bind(&RosBridge::onTemperature, this, std::placeholders::_1)
    );

    hum_sub_ = node_->create_subscription<std_msgs::msg::Float32>(
        "/sensor/humidity",
        10,
        std::bind(&RosBridge::onHumidity, this, std::placeholders::_1)
    );

    gas_sub_ = node_->create_subscription<std_msgs::msg::Int32>(
        "/sensor/gas",
        10,
        std::bind(&RosBridge::onGas, this, std::placeholders::_1)
    );

    flood_sub_ = node_->create_subscription<std_msgs::msg::Bool>(
        "/sensor/flood",
        10,
        std::bind(&RosBridge::onFlood, this, std::placeholders::_1)
    );

    startEnrollClient_ = node_->create_client<face_verification_msgs::srv::StartEnroll>("/face_recognition/start_enroll");
    stopEnrollClient_  = node_->create_client<face_verification_msgs::srv::StopEnroll> ("/face_recognition/stop_enroll");
    retrainClient_     = node_->create_client<std_srvs::srv::Trigger>("/face_recognition/retrain");

    param_client_ = std::make_shared<rclcpp::SyncParametersClient>(node_, "/face_recognition_node");

    rosOk_ = true;
    QMetaObject::invokeMethod(this, [this]() { emit rosOkChanged(); }, Qt::QueuedConnection);

    rclcpp::executors::SingleThreadedExecutor exec;
    exec.add_node(node_);

    while (rclcpp::ok() && !stopRos_.load()) {
        exec.spin_some();
        processParamQueue();
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }

    exec.remove_node(node_);
    param_client_.reset();
    node_.reset();

    rosOk_ = false;
    QMetaObject::invokeMethod(this, [this]() { emit rosOkChanged(); }, Qt::QueuedConnection);

    if (rclcpp::ok()) rclcpp::shutdown();
}

void RosBridge::requestRosStop()
{
    stopRos_.store(true);
}

// -------------------- Kinect callback --------------------

void RosBridge::onKinectRgb(const sensor_msgs::msg::Image::SharedPtr msg)
{
    try {
        cv::Mat temp_mat;
        if (msg->encoding == "rgb8") {
            temp_mat = cv_bridge::toCvCopy(msg, "rgb8")->image.clone();
        } else {
            cv::Mat bgr = cv_bridge::toCvCopy(msg, "bgr8")->image;
            cv::cvtColor(bgr, temp_mat, cv::COLOR_BGR2RGB);
        }

        // --- LOGICA ACTIVĂ PENTRU ENROLL ---
        if (m_enrollState > 0) {
            float yaw = m_geometry.detectAndGetYaw(temp_mat);
            this->processEnrollmentLogic(yaw);
        }
        // -----------------------------------

        QImage img(temp_mat.data, temp_mat.cols, temp_mat.rows, temp_mat.step, QImage::Format_RGB888);
        QImage final_img = img.copy();

        {
            std::lock_guard<std::mutex> lk(frame_mtx_);
            kinect_rgb_ = final_img;
            frameCounter_++;
        }

        QMetaObject::invokeMethod(this, [this]() {
            emit frameCounterChanged();
        }, Qt::QueuedConnection);

    } catch (...) {}
}
// -------------------- Monitoring callback --------------------

void RosBridge::onMonitorRgb(const sensor_msgs::msg::Image::SharedPtr msg)
{
    try {
        cv::Mat temp_mat;
        if (msg->encoding == "rgb8") {
            temp_mat = cv_bridge::toCvCopy(msg, "rgb8")->image.clone();
        } else {
            cv::Mat bgr = cv_bridge::toCvCopy(msg, "bgr8")->image;
            cv::cvtColor(bgr, temp_mat, cv::COLOR_BGR2RGB);
        }

        QImage final_img(temp_mat.data, temp_mat.cols, temp_mat.rows, temp_mat.step, QImage::Format_RGB888);
        final_img = final_img.copy();

        {
            std::lock_guard<std::mutex> lk(monitor_mtx_);
            monitor_rgb_ = final_img;
            monitorFrameCounter_++;
        }

        QMetaObject::invokeMethod(this, [this]() {
            emit monitorFrameCounterChanged();
        }, Qt::QueuedConnection);
    } catch (...) {}
}

// -------------------- Temperature callback --------------------

void RosBridge::onTemperature(const std_msgs::msg::Float32::SharedPtr msg)
{
    const float current_temp = msg->data;
    QMetaObject::invokeMethod(this, [this, current_temp]() {
        m_temperature = current_temp;
        emit temperatureChanged();
    }, Qt::QueuedConnection);
}

// -------------------- Humidity callback --------------------

void RosBridge::onHumidity(const std_msgs::msg::Float32::SharedPtr msg)
{
    const float current_hum = msg->data;
    QMetaObject::invokeMethod(this, [this, current_hum]() {
        m_humidity = current_hum;
        emit humidityChanged();
    }, Qt::QueuedConnection);
}


// -------------------- Gas callback --------------------
void RosBridge::onGas(const std_msgs::msg::Int32::SharedPtr msg)
{
    const int current_gas = msg->data;
    QMetaObject::invokeMethod(this, [this, current_gas]() {
        m_gas = current_gas;
        emit gasChanged();
    }, Qt::QueuedConnection);
}

// -------------------- Flood callback --------------------
void RosBridge::onFlood(const std_msgs::msg::Bool::SharedPtr msg)
{
    const bool current_flood = msg->data;
    QMetaObject::invokeMethod(this, [this, current_flood]() {
        m_flood = current_flood;
        emit floodChanged();
    }, Qt::QueuedConnection);
}
// -------------------- Recognition subscriber --------------------

void RosBridge::onResult(const face_verification_msgs::msg::RecognitionResult::SharedPtr msg)
{
    const QString name = QString::fromStdString(msg->name);
    const QString role = QString::fromStdString(msg->role);
    const float conf = msg->confidence;
    const bool auth = msg->authorized;

    QMetaObject::invokeMethod(this, [this, name, role, conf, auth]() {
        name_ = name;
        role_ = role;
        confidence_ = conf;
        authorized_ = auth;

        emit dataChanged();

        if (!adminFaceMode_ || adminUnlocked_)
            return;

        const bool ok = auth && (role.toLower() == "admin");

        if (ok) {
            adminOkStreak_++;
            setAdminUnlockStatus(QString("Admin face verified (%1/%2)").arg(adminOkStreak_).arg(adminOkRequired_));
            if (adminOkStreak_ >= adminOkRequired_) {
                adminUnlocked_ = true;
                adminFaceMode_ = false;
                setAdminUnlockStatus("Admin unlocked ✅");
                pushRecent("Admin access granted: " + name);
                emit adminUnlockedChanged();
                emit adminFaceModeChanged();
            }
        } else {
            if (adminOkStreak_ != 0) {
                adminOkStreak_ = 0;
                setAdminUnlockStatus("Waiting for ADMIN face...");
            }
        }
    }, Qt::QueuedConnection);
}

// -------------------- Enrollment C++ Logic --------------------

void RosBridge::processEnrollmentLogic(float yaw)
{
    if (m_enrollState <= 0 || m_enrollState > 4) return;

    QMetaObject::invokeMethod(this, [this, yaw]() {
        if (m_enrollState == 1) { // Centru
            updateEnrollStatus(0.1, "Privește drept înainte ⚪");
            if (std::abs(yaw) < 5) m_enrollState = 2; 
        } 
        else if (m_enrollState == 2) { // Stânga
            updateEnrollStatus(0.4, "Întoarce capul la STÂNGA ⬅️");
            if (yaw < -20) m_enrollState = 3;
        }
        else if (m_enrollState == 3) { // Dreapta
            updateEnrollStatus(0.7, "Întoarce capul la DREAPTA ➡️");
            if (yaw > 20) m_enrollState = 4;
        }
        else if (m_enrollState == 4) { // Finish
            updateEnrollStatus(1.0, "Scanare completă! ✅");
            // NU resetăm m_enrollState aici, așteptăm butonul din GUI
        }
    }, Qt::QueuedConnection);
}

void RosBridge::onEnrollStatus(const face_verification_msgs::msg::EnrollStatus::SharedPtr msg)
{
    const QString instr = QString::fromStdString(msg->instruction);
    const float prog = msg->progress;

    QMetaObject::invokeMethod(this, [this, instr, prog]() {
        // Corectează aici:
        this->m_enrollInstruction = instr;
        this->m_enrollProgress = prog;
        emit this->enrollStatusChanged();
    }, Qt::QueuedConnection);
}

// -------------------- Recent list --------------------

void RosBridge::pushRecent(const QString& line)
{
    recent_.prepend(line);
    while (recent_.size() > 5) recent_.removeLast();
    emit recentChanged();
}

// -------------------- Launch log --------------------

void RosBridge::pushLaunchLog(const QString& line)
{
    launchLog_.prepend(line);
    while (launchLog_.size() > 30) launchLog_.removeLast();
    emit launchLogChanged();
}

// -------------------- Enroll services --------------------

void RosBridge::startEnroll(const QString& name, const QString& role)
{
    if (!node_ || !startEnrollClient_) {
        adminStatus_ = "ROS not ready";
        emit adminStatusChanged();
        return;
    }

    if (name.trimmed().isEmpty() || role.trimmed().isEmpty()) {
        adminStatus_ = "Name/Role empty";
        emit adminStatusChanged();
        return;
    }

    if (!startEnrollClient_->wait_for_service(std::chrono::milliseconds(800))) {
        adminStatus_ = "start_enroll service not available";
        emit adminStatusChanged();
        return;
    }

    const QString folder = role.trimmed().toLower() + "_" + name.trimmed();
    QDir().mkpath(datasetRoot() + "/" + folder);

    auto req = std::make_shared<face_verification_msgs::srv::StartEnroll::Request>();
    req->name = name.trimmed().toStdString();
    req->role = role.trimmed().toStdString();

    adminStatus_ = "Sending start_enroll...";
    emit adminStatusChanged();

    // Reset C++ State Machine
    m_enrollState = 1; 
    m_enrollProgress = 0.0;
    m_enrollInstruction = "Pornire înregistrare...";
    emit enrollStatusChanged();

    auto future = startEnrollClient_->async_send_request(
        req,
        [this](rclcpp::Client<face_verification_msgs::srv::StartEnroll>::SharedFuture result) {
            const auto res = result.get();
            QMetaObject::invokeMethod(this, [this, res]() {
                adminStatus_ = res->success
                    ? ("OK: " + QString::fromStdString(res->message))
                    : ("FAIL: " + QString::fromStdString(res->message));
                emit adminStatusChanged();
            }, Qt::QueuedConnection);
        }
    );
}

void RosBridge::startEnrollWithPin(const QString& name, const QString& role, const QString& pin)
{
    startEnroll(name, role);
    if (role.trimmed().toLower() != "admin") return;

    const QString folder = "admin_" + name.trimmed();
    QDir().mkpath(datasetRoot() + "/" + folder);

    QString err;
    if (!writeAdminPinFile(folder, name, pin, &err)) {
        adminStatus_ = "PIN set failed: " + err;
        emit adminStatusChanged();
        return;
    }
    adminStatus_ = "PIN saved for admin";
    emit adminStatusChanged();
}

void RosBridge::stopEnroll()
{
    if (!node_ || !stopEnrollClient_) {
        adminStatus_ = "ROS not ready";
        emit adminStatusChanged();
        return;
    }

    if (!stopEnrollClient_->wait_for_service(std::chrono::milliseconds(800))) {
        adminStatus_ = "stop_enroll service not available";
        emit adminStatusChanged();
        return;
    }

    auto req = std::make_shared<face_verification_msgs::srv::StopEnroll::Request>();
    adminStatus_ = "Sending stop_enroll...";
    emit adminStatusChanged();
    m_enrollState = 0;
    m_enrollProgress = 0.0;
    emit enrollStatusChanged();

    auto future = stopEnrollClient_->async_send_request(
        req,
        [this](rclcpp::Client<face_verification_msgs::srv::StopEnroll>::SharedFuture result) {
            const auto res = result.get();
            QMetaObject::invokeMethod(this, [this, res]() {
                adminStatus_ = res->success
                    ? ("OK: " + QString::fromStdString(res->message))
                    : ("FAIL: " + QString::fromStdString(res->message));
                
                // RESETĂM AICI (În interiorul thread-ului de GUI)
                this->m_enrollState = 0;
                this->m_enrollProgress = 0.0;
                this->m_enrollInstruction = "Așteptare...";
                
                emit adminStatusChanged();
                emit enrollStatusChanged();
                
                // Refresh listă utilizatori să apară cel nou
                this->refreshUsers(); 
            }, Qt::QueuedConnection);
        }
    );
}


void RosBridge::updateEnrollStatus(double progress, QString instruction) {
    m_enrollProgress = progress;
    m_enrollInstruction = instruction;
    emit enrollStatusChanged();
}

// -------------------- Retrain --------------------

void RosBridge::retrainModel()
{
    if (!node_ || !retrainClient_) {
        adminStatus_ = "ROS not ready";
        emit adminStatusChanged();
        return;
    }

    if (!retrainClient_->wait_for_service(std::chrono::milliseconds(800))) {
        adminStatus_ = "retrain service not available";
        emit adminStatusChanged();
        return;
    }

    adminStatus_ = "Retrain requested...";
    emit adminStatusChanged();

    auto req = std::make_shared<std_srvs::srv::Trigger::Request>();
    auto future = retrainClient_->async_send_request(
        req,
        [this](rclcpp::Client<std_srvs::srv::Trigger>::SharedFuture result) {
            const auto res = result.get();
            QMetaObject::invokeMethod(this, [this, res]() {
                adminStatus_ = res->success
                    ? ("RETRAIN OK")
                    : ("RETRAIN FAIL");
                emit adminStatusChanged();
            }, Qt::QueuedConnection);
        }
    );
}

// -------------------- Launch control --------------------

void RosBridge::startLaunch()
{
    if (launchRunning_) return;

    // Curățăm orice nod de senzori care ar fi putut rămâne "agățat"
   // În loc de QProcess::execute("pkill -f sensors_node");
QProcess::execute("pkill", QStringList() << "-f" << "sensors_node");

    if (!sensorsProc_) {
        sensorsProc_ = new QProcess(this);
    }
    
    const QString sensorsCmd = "source ~/ros2_ws/install/setup.bash && exec setsid ros2 run sensors_pkg sensors_node";
    sensorsProc_->start("bash", QStringList() << "-lc" << sensorsCmd);

    // 2. Pregătim și pornim Camera/Recunoașterea
    if (!launchProc_) {
        launchProc_ = new QProcess(this);
        connect(launchProc_, &QProcess::readyReadStandardOutput, this, [this]() {
            const QString out = QString::fromUtf8(launchProc_->readAllStandardOutput());
            for (const QString& line : out.split('\n')) {
                if (!line.trimmed().isEmpty()) pushLaunchLog(line.trimmed());
            }
        });
        connect(launchProc_, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this, [this](int code) {
            Q_UNUSED(code);
            launchRunning_ = false;
            emit launchRunningChanged();
            launchStatus_ = "Stopped";
            emit launchStatusChanged();
        });
    }

    const QString cmd = "source ~/ros2_ws/install/setup.bash && exec setsid ros2 launch camera_acces camera_acces.launch.py";
    launchProc_->start("bash", QStringList() << "-lc" << cmd);

    launchRunning_ = true;
    launchStatus_ = "Running";
    pushRecent("Recognition system started");
    emit launchRunningChanged();
    emit launchStatusChanged();
}

void RosBridge::stopLaunch()
{
    if (!launchRunning_) return;

    // Oprim Camera (Launch principal)
    if (launchProc_ && launchProc_->processId() > 0) {
        const qint64 pid = launchProc_->processId();
        ::kill(-pid, SIGINT); 
    }

    // Oprim Senzorii
    if (sensorsProc_ && sensorsProc_->processId() > 0) {
        const qint64 s_pid = sensorsProc_->processId();
        ::kill(-s_pid, SIGINT); 
    }

    launchRunning_ = false;
    launchStatus_ = "Stopped";
    pushRecent("Recognition and Sensors stopped");
    emit launchRunningChanged();
    emit launchStatusChanged();
}
// -------------------- Monitoring camera control --------------------

void RosBridge::startMonitoringCamera(int deviceIndex)
{
    if (monitoringRunning_) return;

    if (!monitoringProc_) {
        monitoringProc_ = new QProcess(this);
        connect(monitoringProc_, &QProcess::readyReadStandardOutput, this, [this]() {
            const QString out = QString::fromUtf8(monitoringProc_->readAllStandardOutput());
            for (const QString& line : out.split('\n')) if (!line.trimmed().isEmpty()) pushLaunchLog("[MON] " + line.trimmed());
        });
        connect(monitoringProc_, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this, [this](int code) {
            Q_UNUSED(code);
            monitoringRunning_ = false;
            emit monitoringRunningChanged();
        });
    }

    const QString cmd = "source ~/ros2_ws/install/setup.bash && exec setsid ros2 run monitoring_camera monitoring_camera_node --ros-args -p device_index:=" + QString::number(deviceIndex);
    monitoringProc_->start("bash", QStringList() << "-lc" << cmd);
    monitoringRunning_ = true;
    pushRecent("Monitoring camera active");
    emit monitoringRunningChanged();
}

void RosBridge::stopMonitoringCamera()
{
    if (!monitoringProc_ || !monitoringRunning_) return;
    const qint64 pid = monitoringProc_->processId();
    if (pid > 0) ::kill(-pid, SIGINT);
    monitoringRunning_ = false;
    pushRecent("Monitoring camera deactivated");
    emit monitoringRunningChanged();
}

// -------------------- Users list --------------------

void RosBridge::refreshUsers()
{
    users_.clear();
    const QString datasetPath = datasetRoot();
    QDir ds(datasetPath);
    if (!ds.exists()) return;

    ds.setFilter(QDir::Dirs | QDir::NoDotAndDotDot);
    QFileInfoList dirs = ds.entryInfoList();
    for (const QFileInfo& info : dirs) {
        const QString folderName = info.fileName();
        QString role = "user";
        QString person = folderName;
        int idx = folderName.indexOf("_");
        if (idx > 0) { role = folderName.left(idx); person = folderName.mid(idx + 1); }
        QDir udir(info.absoluteFilePath());
        int samples = udir.entryList(QStringList() << "*.png" << "*.jpg", QDir::Files).size();
        QVariantMap m; m["folder"] = folderName; m["role"] = role; m["name"] = person; m["samples"] = samples;
        users_.append(m);
    }
    emit usersChanged();
}

bool RosBridge::deleteUser(const QString& folder)
{
    const QString absPath = datasetRoot() + "/" + folder.trimmed();
    QDir dir(absPath);
    if (!dir.exists()) return false;
    bool ok = dir.removeRecursively();
    refreshUsers();
    return ok;
}

// -------------------- Admin unlock logic --------------------

void RosBridge::setAdminUnlockStatus(const QString& s)
{
    adminUnlockStatus_ = s;
    emit adminUnlockStatusChanged();
}

void RosBridge::startAdminFaceUnlock()
{
    adminUnlocked_ = false; adminFaceMode_ = true; adminOkStreak_ = 0;
    setAdminUnlockStatus("Waiting for ADMIN face...");
    emit adminUnlockedChanged(); emit adminFaceModeChanged();
}

void RosBridge::cancelAdminFaceUnlock()
{
    adminFaceMode_ = false; setAdminUnlockStatus("Admin locked");
    emit adminFaceModeChanged();
}

void RosBridge::resetAdminUnlock()
{
    adminUnlocked_ = false; adminFaceMode_ = false;
    setAdminUnlockStatus("Admin locked");
    emit adminUnlockedChanged(); emit adminFaceModeChanged();
}

bool RosBridge::setAdminPin(const QString& name, const QString& pin)
{
    const QString folder = findAdminFolderForName(name);
    if (folder.isEmpty()) return false;
    QString err;
    return writeAdminPinFile(folder, name, pin, &err);
}

bool RosBridge::unlockAdminWithPin(const QString& name, const QString& pin)
{
    const QString folder = findAdminFolderForName(name);
    if (folder.isEmpty()) return false;
    QString err;
    bool ok = readAdminPinFileAndCheck(folder, name, pin, &err);
    if (ok) {
        adminUnlocked_ = true; adminFaceMode_ = false;
        setAdminUnlockStatus("Admin unlocked ✅");
        pushRecent("Admin access via PIN: " + name);
        emit adminUnlockedChanged(); emit adminFaceModeChanged();
    }
    return ok;
}

// -------------------- Runtime Tuning --------------------

void RosBridge::setRecognitionThreshold(double thr)
{
    std::lock_guard<std::mutex> lk(param_mtx_);
    ParamCmd c; c.type = ParamCmd::Type::SetThreshold; c.thr = thr;
    param_q_.push(c);
}

void RosBridge::setStableRequired(int n)
{
    std::lock_guard<std::mutex> lk(param_mtx_);
    ParamCmd c; c.type = ParamCmd::Type::SetStable; c.stable = n;
    param_q_.push(c);
}

void RosBridge::refreshRecognitionParams()
{
    std::lock_guard<std::mutex> lk(param_mtx_);
    ParamCmd c;
    c.type = ParamCmd::Type::RefreshReadback;
    param_q_.push(c);
}

void RosBridge::processParamQueue()
{
    if (!param_client_) return;
    ParamCmd cmd;
    {
        std::lock_guard<std::mutex> lk(param_mtx_);
        if (param_q_.empty()) return;
        cmd = param_q_.front(); param_q_.pop();
    }
    if (!param_client_->wait_for_service(std::chrono::milliseconds(50))) return;
    if (cmd.type == ParamCmd::Type::SetThreshold) param_client_->set_parameters({ rclcpp::Parameter("recognition_threshold", cmd.thr) });
}

RosBridge::~RosBridge()
{
    // Dezactivăm sistemele prin PID dacă sunt active
    if (launchProc_ && launchProc_->processId() > 0) {
        ::kill(-launchProc_->processId(), SIGKILL);
    }
    if (sensorsProc_ && sensorsProc_->processId() > 0) {
        ::kill(-sensorsProc_->processId(), SIGKILL);
    }

    // CURĂȚENIE FORȚATĂ (Blocantă)
    // Folosim un QProcess separat, fără părinte (fără 'this'), ca să supraviețuiască distrugerii RosBridge
    QProcess cleanup;
    cleanup.start("pkill", QStringList() << "-f" << "sensors_node");
    cleanup.waitForFinished(1000); // Așteptăm maxim o secundă să se propage kill-ul

    QProcess cleanup2;
    cleanup2.start("pkill", QStringList() << "-f" << "camera_acces");
    cleanup2.waitForFinished(1000);
}