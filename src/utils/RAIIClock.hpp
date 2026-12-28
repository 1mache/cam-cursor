#pragma once
// dev mode only: compiled out otherwise
#ifdef CAM_CURSOR_DEV_MODE
#include <chrono>
#include <iostream>
#include <cstdint>

namespace camcursor
{

// records time passed in its scope in millis
class RAIIClock
{
public:
    explicit RAIIClock(int64_t* measured_ms_out = nullptr)
    : c_start_time(steady_clock::now()), c_measured_ms_out(measured_ms_out), c_id(s_id++)
    {}

    ~RAIIClock()
    {
        using std::chrono::milliseconds;
        int64_t millis = std::chrono::duration_cast<milliseconds>(steady_clock::now() - c_start_time)
                                                                .count();
        if (c_measured_ms_out)
        {
            *c_measured_ms_out = millis;
        }
        else
        {
            std::cout << "Clock " << c_id << " measured: " << millis << "ms" << '\n';
        }
    }
private:
    using steady_clock = std::chrono::steady_clock;

    static inline uint16_t s_id = 0;

    const steady_clock::time_point c_start_time;
    int64_t* const                 c_measured_ms_out; // address where to store the result
    const uint16_t                 c_id;
};

} // namespace camcursor
#endif // CAM_CURSOR_DEV_MODE
