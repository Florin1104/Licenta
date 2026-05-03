#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QProcess>
#include <QImage>
#include <atomic>
#include <memory>
#include <mutex>
#include <queue>

#include <rclcpp/rclcpp.hpp>
#include <rclcpp/parameter_client.hpp>
#include <std_srvs/srv/trigger.hpp>
#include <sensor_msgs/msg/image.hpp>
#include <cv_bridge/cv_bridge.hpp>
#include <opencv2/opencv.hpp>
#include <std_msgs/msg/float32.hpp>
#include <std_msgs/msg/int32.hpp>
#include <std_msgs/msg/bool.hpp>
#include <geometry_msgs/msg/vector3.hpp>

#include "face_verification_msgs/msg/recognition_result.hpp"
#include "face_verification_msgs/msg/enroll_status.hpp"
#include "face_verification_msgs/srv/start_enroll.hpp"
#include "face_verification_msgs/srv/stop_enroll.hpp"
#include "FaceGeometry.hpp"

class RosBridge : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QString name READ name NOTIFY dataChanged)
    Q_PROPERTY(QString role READ role NOTIFY dataChanged)
    Q_PROPERTY(float confidence READ confidence NOTIFY dataChanged)
    Q_PROPERTY(bool authorized READ authorized NOTIFY dataChanged)
    Q_PROPERTY(QVariantList recent READ recent NOTIFY recentChanged)
    Q_PROPERTY(bool rosOk READ rosOk NOTIFY rosOkChanged)
    Q_PROPERTY(QString launchStatus READ launchStatus NOTIFY launchStatusChanged)
    Q_PROPERTY(bool launchRunning READ launchRunning NOTIFY launchRunningChanged)
    Q_PROPERTY(QVariantList launchLog READ launchLog NOTIFY launchLogChanged)
    Q_PROPERTY(QString adminStatus READ adminStatus NOTIFY adminStatusChanged)
    Q_PROPERTY(QVariantList users READ users NOTIFY usersChanged)
    Q_PROPERTY(QString usersStatus READ usersStatus NOTIFY usersStatusChanged)
    Q_PROPERTY(bool adminUnlocked READ adminUnlocked NOTIFY adminUnlockedChanged)
    Q_PROPERTY(bool adminFaceMode READ adminFaceMode NOTIFY adminFaceModeChanged)
    Q_PROPERTY(QString adminUnlockStatus READ adminUnlockStatus NOTIFY adminUnlockStatusChanged)
    Q_PROPERTY(double recThreshold READ recThreshold NOTIFY recThresholdChanged)
    Q_PROPERTY(int stableRequired READ stableRequired NOTIFY stableRequiredChanged)
    Q_PROPERTY(bool faceNodeOnline READ faceNodeOnline NOTIFY faceNodeOnlineChanged)
    Q_PROPERTY(int frameCounter READ frameCounter NOTIFY frameCounterChanged)
    Q_PROPERTY(bool monitoringRunning READ monitoringRunning NOTIFY monitoringRunningChanged)
    Q_PROPERTY(int monitorFrameCounter READ monitorFrameCounter NOTIFY monitorFrameCounterChanged)
    Q_PROPERTY(float temperature READ temperature NOTIFY temperatureChanged)
    Q_PROPERTY(float humidity READ humidity NOTIFY humidityChanged)
    Q_PROPERTY(int gas READ gas NOTIFY gasChanged)
    Q_PROPERTY(bool flood READ flood NOTIFY floodChanged)

    // Proprietățile pentru Enroll (unificate)
    Q_PROPERTY(double enrollProgress READ enrollProgress NOTIFY enrollStatusChanged)
    Q_PROPERTY(QString enrollInstruction READ enrollInstruction NOTIFY enrollStatusChanged)

public:
    explicit RosBridge(QObject* parent = nullptr);
    ~RosBridge() override;

    void startRos(int argc, char** argv);
    Q_INVOKABLE void requestRosStop();

    // Getters
    QString name() const { return name_; }
    QString role() const { return role_; }
    float confidence() const { return confidence_; }
    bool authorized() const { return authorized_; }
    QVariantList recent() const { return recent_; }
    bool rosOk() const { return rosOk_; }
    QString launchStatus() const { return launchStatus_; }
    bool launchRunning() const { return launchRunning_; }
    QVariantList launchLog() const { return launchLog_; }
    QString adminStatus() const { return adminStatus_; }
    QVariantList users() const { return users_; }
    QString usersStatus() const { return usersStatus_; }
    bool adminUnlocked() const { return adminUnlocked_; }
    bool adminFaceMode() const { return adminFaceMode_; }
    QString adminUnlockStatus() const { return adminUnlockStatus_; }
    double recThreshold() const { return recThreshold_; }
    int stableRequired() const { return stableRequired_; }
    bool faceNodeOnline() const { return faceNodeOnline_; }
    int frameCounter() const { return frameCounter_; }
    bool monitoringRunning() const { return monitoringRunning_; }
    int monitorFrameCounter() const { return monitorFrameCounter_; }
    float temperature() const { return m_temperature; }
    float humidity() const { return m_humidity; }
    int gas() const { return m_gas; }
    bool flood() const { return m_flood; }
    double enrollProgress() const { return m_enrollProgress; }
    QString enrollInstruction() const { return m_enrollInstruction; }

    QImage currentKinectRgb() const;
    QImage currentMonitorRgb() const;

    // Invokables
    Q_INVOKABLE void startEnroll(const QString& name, const QString& role);
    Q_INVOKABLE void startEnrollWithPin(const QString& name, const QString& role, const QString& pin);
    Q_INVOKABLE void stopEnroll();
    Q_INVOKABLE void retrainModel();
    Q_INVOKABLE void startLaunch();
    Q_INVOKABLE void stopLaunch();
    Q_INVOKABLE void refreshUsers();
    Q_INVOKABLE bool deleteUser(const QString& folder);
    Q_INVOKABLE void startAdminFaceUnlock();
    Q_INVOKABLE void cancelAdminFaceUnlock();
    Q_INVOKABLE void resetAdminUnlock();
    Q_INVOKABLE bool unlockAdminWithPin(const QString& name, const QString& pin);
    Q_INVOKABLE bool setAdminPin(const QString& name, const QString& pin);
    Q_INVOKABLE void setRecognitionThreshold(double thr);
    Q_INVOKABLE void setStableRequired(int n);
    Q_INVOKABLE void refreshRecognitionParams();
    Q_INVOKABLE void startMonitoringCamera(int deviceIndex = 2);
    Q_INVOKABLE void stopMonitoringCamera();

signals:
    void dataChanged();
    void recentChanged();
    void rosOkChanged();
    void launchStatusChanged();
    void launchRunningChanged();
    void launchLogChanged();
    void adminStatusChanged();
    void usersChanged();
    void usersStatusChanged();
    void adminUnlockedChanged();
    void adminFaceModeChanged();
    void adminUnlockStatusChanged();
    void recThresholdChanged();
    void stableRequiredChanged();
    void faceNodeOnlineChanged();
    void frameCounterChanged();
    void monitoringRunningChanged();
    void monitorFrameCounterChanged();
    void enrollStatusChanged();
    void temperatureChanged();
    void humidityChanged();
    void gasChanged();
    void floodChanged();

private:
    void onResult(const face_verification_msgs::msg::RecognitionResult::SharedPtr msg);
    void onKinectRgb(const sensor_msgs::msg::Image::SharedPtr msg);
    void onMonitorRgb(const sensor_msgs::msg::Image::SharedPtr msg);
    void onTemperature(const std_msgs::msg::Float32::SharedPtr msg);
    void onHumidity(const std_msgs::msg::Float32::SharedPtr msg);
    void onGas(const std_msgs::msg::Int32::SharedPtr msg);
    void onFlood(const std_msgs::msg::Bool::SharedPtr msg);
    void onEnrollStatus(const face_verification_msgs::msg::EnrollStatus::SharedPtr msg);
    
    // Logica procesare inrolare (Yaw)
    void processEnrollmentLogic(float yaw);
    void updateEnrollStatus(double progress, QString instruction);

    void pushRecent(const QString& line);
    void pushLaunchLog(const QString& line);
    void setAdminUnlockStatus(const QString& s);
    void processParamQueue();
    void setFaceNodeOnline(bool online);

    QString datasetRoot() const;
    QString computePinHash(const QString& name, const QString& pin) const;
    bool writeAdminPinFile(const QString& folderName, const QString& name, const QString& pin, QString* err = nullptr);
    bool readAdminPinFileAndCheck(const QString& folderName, const QString& name, const QString& pin, QString* err = nullptr);
    QString findAdminFolderForName(const QString& name) const;

private:
    std::shared_ptr<rclcpp::Node> node_;
    rclcpp::Subscription<face_verification_msgs::msg::RecognitionResult>::SharedPtr sub_;
    rclcpp::Subscription<sensor_msgs::msg::Image>::SharedPtr kinect_rgb_sub_;
    rclcpp::Subscription<sensor_msgs::msg::Image>::SharedPtr monitor_rgb_sub_;
    rclcpp::Subscription<face_verification_msgs::msg::EnrollStatus>::SharedPtr enroll_status_sub_;
    rclcpp::Subscription<std_msgs::msg::Float32>::SharedPtr temp_sub_;
    rclcpp::Subscription<std_msgs::msg::Float32>::SharedPtr hum_sub_;
    rclcpp::Subscription<geometry_msgs::msg::Vector3>::SharedPtr face_pose_sub_;
    rclcpp::Subscription<std_msgs::msg::Int32>::SharedPtr gas_sub_;
    rclcpp::Subscription<std_msgs::msg::Bool>::SharedPtr flood_sub_;


    rclcpp::Client<face_verification_msgs::srv::StartEnroll>::SharedPtr startEnrollClient_;
    rclcpp::Client<face_verification_msgs::srv::StopEnroll>::SharedPtr stopEnrollClient_;
    rclcpp::Client<std_srvs::srv::Trigger>::SharedPtr retrainClient_;
    std::shared_ptr<rclcpp::SyncParametersClient> param_client_;

    struct ParamCmd {
        enum class Type { SetThreshold, SetStable, RefreshReadback } type;
        double thr{0.0};
        int stable{0};
    };
    std::mutex param_mtx_;
    std::queue<ParamCmd> param_q_;
    FaceGeometry m_geometry;

    std::atomic_bool stopRos_{false};
    bool rosOk_{false};
    QString name_{"-"};
    QString role_{"-"};
    float confidence_{0.0f};
    bool authorized_{false};
    QVariantList recent_;
    QProcess* launchProc_{nullptr};
    bool launchRunning_{false};
    QString launchStatus_{"Not running"};
    QVariantList launchLog_;
    QString adminStatus_{"-"};
    QVariantList users_;
    QString usersStatus_{"-"};
    bool adminUnlocked_{false};
    bool adminFaceMode_{false};
    QString adminUnlockStatus_{"Admin locked"};
    int adminOkStreak_{0};
    const int adminOkRequired_{3};
    double recThreshold_{70.0};
    int stableRequired_{3};
    bool faceNodeOnline_{false};
    
    // Variabile Enroll
    double m_enrollProgress = 0.0;
    QString m_enrollInstruction = "Așteptare...";
    int m_enrollState = 0; // 0:IDLE, 1:CENTER, 2:LEFT, 3:RIGHT, 4:FINISH

    float m_temperature = 0.0f;
    float m_humidity = 0.0f;
    int m_gas = 0;
    bool m_flood = false;

    mutable std::mutex frame_mtx_;
    QImage kinect_rgb_;
    int frameCounter_{0};

    QProcess* monitoringProc_{nullptr};
    bool monitoringRunning_{false};
    mutable std::mutex monitor_mtx_;
    QImage monitor_rgb_;
    int monitorFrameCounter_{0};

    QProcess* sensorsProc_{nullptr};
};
