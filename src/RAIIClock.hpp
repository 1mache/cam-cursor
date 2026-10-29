#pragma once
#include <chrono>
#include <iostream>
#include <cstdint>


// records time passed in its scope in millis
class RAIIClock
{
    using steady_clock = std::chrono::steady_clock;

    static inline uint16_t s_id = 0;

    steady_clock::time_point _start_time{};
    int64_t*                 _measured_ms_out{}; // address where to store the result
    uint16_t                 _id;

    public:
    explicit RAIIClock(int64_t* measured_ms_out = nullptr)
    : _start_time(steady_clock::now()), _measured_ms_out(measured_ms_out), _id(s_id++) 
    {}
    
    ~RAIIClock()
    {
        using std::chrono::milliseconds;
        int64_t millis = std::chrono::duration_cast<milliseconds>(steady_clock::now() - _start_time)
                                                                .count();
        if (_measured_ms_out) 
        {
            *_measured_ms_out = millis;
        }
        else
        {
            std::cout << "Clock " << _id << " measured: " << millis << "ms" << '\n';
        }
    }
};