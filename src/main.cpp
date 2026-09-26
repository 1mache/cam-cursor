#include <onnxruntime_cxx_api.h>
#include <opencv2/opencv.hpp>
#include <opencv2/core.hpp>
#include <opencv2/videoio.hpp>
#include <opencv2/highgui.hpp>
#include <windows.h>

#include <iostream>

// default camera
static constexpr int DEVICE_ID = 0;
static constexpr int API_ID    = cv::CAP_ANY;
static constexpr int ESC_KEY   = 27;

int main()
{
    cv::Mat frame;
    cv::VideoCapture capture;
    
    capture.open(DEVICE_ID, API_ID);
    if(!capture.isOpened())
    {
        std::cout << "Error: failed to open camera\n"; 
        return EXIT_FAILURE;
    }

    while(true)
    {
        capture.read(frame);
        if(frame.empty())
        {
            std::cout << "Error: blank frame read\n";
            return EXIT_FAILURE;
        }

        cv::Mat ff; 
        cv::flip(frame, ff, 1);

        cv::imshow("Live cam", ff);
        if(cv::waitKey(5) == ESC_KEY)
        {
            std::cout << "Esc pressed. Terminating.";
            break;
        }
    }

    return 0;
}
