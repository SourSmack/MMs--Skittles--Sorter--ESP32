#include "Sorter.hpp"
#include "Mission.hpp"
#include "EventGroup.hpp"
#include "Nema.hpp"
#include "ScurvePlanner.hpp"
#include "FastAccelWrapper.hpp"
#include "EventGroupIsrTransoptor.hpp"
#include "Camera.hpp"
#include "esp_log.h"

#define TOP_STEP_PIN int8_t(GPIO_NUM_32)
#define TOP_DIR_PIN GPIO_NUM_33

#define BOT_STEP_PIN GPIO_NUM_25
#define BOT_DIR_PIN GPIO_NUM_26

#define PHOTO_PIN GPIO_NUM_27
#define EMITTER_PIN GPIO_NUM_14

#define UART0_TX GPIO_NUM_1
#define UART0_RX GPIO_NUM_3

using TaskType       = Mission<TaskHandle_t, EventGroup<EventGroupHandle_t>, fromParentEvent, fromChildEvent>;
using EventFlagsType = EventGroup<EventGroupHandle_t>;
using PlannerType    = ScurvePlanner<moveBlock_t, TaskType>;
using StepperType    = FastAccelWrapper;
// Nema's task carries its own named bit (plannersQueueFull) in the parent -> child layout.
using NemaTaskType   = Mission<TaskHandle_t, EventGroup<EventGroupHandle_t>, NemaFromParentEvent, fromChildEvent>;
using EngineType     = Nema<PlannerType, StepperType, NemaTaskType>;

using genericSorter = Sorter<
    EventFlagsType,
    TaskType,
    EngineType,
    EventGroupIsrTransoptor,
    EngineType,
    Camera
>;

struct UserHardwareConfiguration
{
    etl::optional< EventFlagsType > eventFlags;

    etl::optional< EventGroupIsrTransoptor > slideSensor;
    etl::optional< StepperType > slideStepper;
    etl::optional< PlannerType > slidePlanner;
    etl::optional< EngineType > slideEngine;

    etl::optional< Camera > disksSensor;
    etl::optional< StepperType > disksStepper;
    etl::optional< PlannerType > disksPlanner;
    etl::optional< EngineType > disksEngine;
};

static void plannerEnqueueAdapter(const Scurve::RESULT &) {}

bool peripheralsCreation( UserHardwareConfiguration &peripherals , etl::optional< genericSorter > &sorter );

extern "C" void app_main(void)
{
    UserHardwareConfiguration peripherals;
    etl::optional< genericSorter > opt_sorter;

    if ( !peripheralsCreation( peripherals , opt_sorter ) ){
        ESP_LOGE("CONFIG", "Peripherals configuration accured error");
        return;
    }
    auto &sorter = *opt_sorter;

    sorter.startSorting();
    auto status{ sorterErrFlags{} };
    while (true){
        status = sorter.getStatus();
        if ( status == ErrCode::OK || status == ErrCode::busy ){
            continue;
        }

        ESP_LOGE("ERROR", "Peripherals error accured: %u", static_cast<unsigned>(static_cast<uint16_t>(status.rawMask)));
        sorter.stopSorting();
        /*
         whole device reset routine
         either hand reset or automatic routine for reset
         */
        break;
    }

    while (true){
        //  MAIN LOOP SOMEHOW ESCAPED
        ESP_LOGE("APP_MAIN", "Program somehow run away");
        vTaskDelay( pdMS_TO_TICKS(1000) );
    }
}

bool peripheralsCreation( UserHardwareConfiguration &peripherals , etl::optional< genericSorter > &sorter )
{
    auto& [ eventFlags,
            slideSensor, slideStepper, slidePlanner, slideEngine,
            disksSensor, disksStepper, disksPlanner, disksEngine ] = peripherals;

    // EventGroup owns its kernel object (static buffer inside) - construct it in place.
    eventFlags.emplace();

    if ( slideSensor = EventGroupIsrTransoptor::create( PHOTO_PIN, EMITTER_PIN, eventFlags->handle(), BIT_TRANSOPTOR_INPUT );
         slideSensor == etl::nullopt )
        return false;

    if ( slideStepper = StepperType::create( BOT_STEP_PIN, BOT_DIR_PIN );
         slideStepper == etl::nullopt )
        return false;

    // Objects owning a task are non-movable (the task holds `this`) - construct them in place.
    slidePlanner.emplace( plannerEnqueueAdapter );

    slideEngine.emplace( BOT_STEP_PIN, BOT_DIR_PIN, *slidePlanner, *slideStepper );

    if ( disksSensor = Camera::create( COLORSENSOR_RX_BUFF_SIZE, 10, uart_config_t{}, UART_NUM_1, UART0_TX, UART0_RX, *eventFlags );
         disksSensor == etl::nullopt )
        return false;

    if ( disksStepper = StepperType::create( TOP_STEP_PIN, TOP_DIR_PIN );
         disksStepper == etl::nullopt )
        return false;

    disksPlanner.emplace( plannerEnqueueAdapter );

    disksEngine.emplace( TOP_STEP_PIN, TOP_DIR_PIN, *disksPlanner, *disksStepper );

    sorter.emplace( *eventFlags, *slideEngine, *slideSensor, *disksEngine, *disksSensor );

    return true;
}
