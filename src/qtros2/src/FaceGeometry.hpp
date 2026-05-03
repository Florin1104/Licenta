#pragma once
#include <opencv2/opencv.hpp>
#include <vector>
#include <cmath>

class FaceGeometry {
public:
    FaceGeometry() {
        // Model 3D simplificat
        modelPoints = {
            {0.0f, 0.0f, 0.0f}, {0.0f, -330.0f, -65.0f},
            {-225.0f, 170.0f, -135.0f}, {225.0f, 170.0f, -135.0f},
            {-150.0f, -150.0f, -125.0f}, {150.0f, -150.0f, -125.0f}
        };
        // Folosim un model care există deja pe orice sistem cu OpenCV
        std::string path = "/usr/share/opencv4/haarcascades/haarcascade_frontalface_default.xml";
        faceCascade.load(path);
    }

    float detectAndGetYaw(cv::Mat& frame) {
        cv::Mat gray;
        cv::cvtColor(frame, gray, cv::COLOR_RGB2GRAY);
        
        std::vector<cv::Rect> faces;
        faceCascade.detectMultiScale(gray, faces, 1.1, 5);

        if (faces.empty()) return 0.0f;

        // Estimăm punctele feței bazat pe dreptunghiul detectat (Bounding Box)
        cv::Rect f = faces[0];
        std::vector<cv::Point2d> imagePoints;
        imagePoints.push_back(cv::Point2d(f.x + f.width/2, f.y + f.height/2)); // Nas
        imagePoints.push_back(cv::Point2d(f.x + f.width/2, f.y + f.height));   // Bărbie
        imagePoints.push_back(cv::Point2d(f.x + f.width*0.3, f.y + f.height*0.4)); // Ochi S
        imagePoints.push_back(cv::Point2d(f.x + f.width*0.7, f.y + f.height*0.4)); // Ochi D
        imagePoints.push_back(cv::Point2d(f.x + f.width*0.3, f.y + f.height*0.8)); // Gură S
        imagePoints.push_back(cv::Point2d(f.x + f.width*0.7, f.y + f.height*0.8)); // Gură D

        return calculateYaw(imagePoints, frame.cols, frame.rows);
    }

private:
    float calculateYaw(const std::vector<cv::Point2d>& imgPts, int w, int h) {
        cv::Mat rvec, tvec, camMat = (cv::Mat_<double>(3,3) << w, 0, w/2, 0, w, h/2, 0, 0, 1);
        cv::solvePnP(modelPoints, imgPts, camMat, cv::Mat::zeros(4,1,CV_64F), rvec, tvec);
        cv::Mat rotM; cv::Rodrigues(rvec, rotM);
        return atan2(rotM.at<double>(0,2), rotM.at<double>(2,2)) * 180.0 / M_PI;
    }

    std::vector<cv::Point3d> modelPoints;
    cv::CascadeClassifier faceCascade;
};