#include <onnxruntime_cxx_api.h>
#include <opencv2/opencv.hpp>
#include <windows.h>

#include <iostream>

int main()
{
    std::cout << "HandMouse scaffold running\n"
              << "OpenCV " << cv::getVersionString() << '\n'
              << "ONNX Runtime " << OrtGetApiBase()->GetVersionString() << '\n'
              << "Screen " << GetSystemMetrics(SM_CXSCREEN) << 'x'
              << GetSystemMetrics(SM_CYSCREEN) << '\n';
}
