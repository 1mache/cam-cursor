#include <opencv2/videoio.hpp>
#include <spdlog/spdlog.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/sinks/basic_file_sink.h>
#include <windows.h>

#include "app/App.hpp"
#include "utils/Utility.hpp"

namespace camcursor
{
namespace
{
// default camera
constexpr int DEVICE_ID = 0;
constexpr int API_ID    = cv::CAP_ANY;

void loggerInit()
{
    auto log_console = std::make_shared<spdlog::sinks::stderr_color_sink_mt>();
    auto log_file    = std::make_shared<spdlog::sinks::basic_file_sink_mt>("logs/cam-cursor.log", true);

    auto logger = std::make_shared<spdlog::logger>("cam-cursor", spdlog::sinks_init_list{log_console, log_file});
    spdlog::set_default_logger(logger);
    spdlog::flush_on(spdlog::level::warn);
    spdlog::set_pattern("[%H:%M:%S.%e] [%^%l%$] %v");

    #ifdef DEBUG
    // by default its info
        spdlog::set_level(spdlog::level::debug);
    #endif
}

cv::VideoCapture createVideoCapture()
{
    cv::VideoCapture capture;
    capture.open(DEVICE_ID, API_ID);
    assertFatal(capture.isOpened(), "Failed to open camera");
    capture.set(cv::CAP_PROP_BUFFERSIZE, 1);   // newest frame, not queued old ones
    capture.set(cv::CAP_PROP_FPS, 60);         // if the camera supports it
    
    return capture;
}
} // namespace
} // namespace camcursor

int main()
{
    using namespace camcursor;

    // both must happen before App is constructed: its members log errors and create windows
    loggerInit();
    // to get cursor position in raw pixels
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2); // Win10 1703+

    App app{createVideoCapture()};
    app.run();
    return 0;
}
