#pragma once

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include <etl/circular_buffer.h>
#include <etl/optional.h>

#include "moveStructures.hpp"
#include "Mission.hpp"
#include "scurve.h"

template< class InMove, class Mission_t >
class ScurvePlanner 
{
private:
    using OutMove = Scurve::RESULT;
    
    // Named bits of the task's parent -> child layout (Mission_t::fromParentEvent).
    using FromParentEvent = typename Mission_t::fromParentEvent;
    
    static constexpr int MAXBUFFOR { 64 };
    etl::circular_buffer<InMove, MAXBUFFOR> movesQ{}; 
    
    void (*destinationEnqueue)(const OutMove &move) { nullptr };

    // Task entry point stays private: only this class binds it (with `this`) to its own task.
    static void scurveTask(typename Mission_t::Context &ctx, void *arg);

    Mission_t task;

public:
    friend class ScurveTesting;

    static constexpr uint32_t DEFAULT_STACK_SIZE { 2048 };
    static constexpr uint32_t DEFAULT_PRIORITY   { 4 };

    explicit ScurvePlanner(void (*pDestinationEnqueue)(const OutMove &move) = nullptr,
                           uint32_t stackSize = DEFAULT_STACK_SIZE,
                           uint32_t priority  = DEFAULT_PRIORITY);

    // The owned task holds `this` - the object must never be copied or moved.
    // Construct it in place (e.g. etl::optional::emplace).
    ScurvePlanner(const ScurvePlanner &) = delete;
    ScurvePlanner &operator=(const ScurvePlanner &) = delete;

    void calculateFrequency(const InMove &move, void (*pEnqueue)(const OutMove &move) = nullptr);

    bool stop();
    
    bool start(void (*enqueueAdapter)(const OutMove &move) = nullptr);

    bool pause();

    bool resume();

    bool enqueue(const InMove &motion);
};


#include "../ScurvePlanner.cpp"
