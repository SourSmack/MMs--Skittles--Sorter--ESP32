#include "Mission.hpp"
#include "ConceptsConfig.hpp"
#include "Nema.hpp"              // NemaFromParentEvent (custom layout)
#include "gmock/gmock.h"
#include "gtest/gtest.h"

class MockFreeRTOS {
public:
    MOCK_METHOD(BaseType_t, xTaskGenericNotify, (TaskHandle_t, UBaseType_t, uint32_t, eNotifyAction, uint32_t*));
    
    MOCK_METHOD(BaseType_t, xTaskCreatePinnedToCore, (TaskFunction_t, const char*, const configSTACK_DEPTH_TYPE, void*, UBaseType_t, TaskHandle_t*, const BaseType_t));
    
    MOCK_METHOD(void, vTaskDelay, (const TickType_t));
    
    MOCK_METHOD(BaseType_t, xTaskGenericNotifyWait, (UBaseType_t, uint32_t, uint32_t, uint32_t*, TickType_t));

    MOCK_METHOD(void , myTaskYield , () );
};

MockFreeRTOS* g_freeRTOS = nullptr;
TaskHandle_t g_testTaskHandle = nullptr; 

extern "C" {

BaseType_t __real_xTaskGenericNotify(TaskHandle_t xTaskToNotify, UBaseType_t uxIndexToNotify, uint32_t ulValue, eNotifyAction eAction, uint32_t *pulPreviousNotificationValue);
BaseType_t __real_xTaskCreatePinnedToCore(TaskFunction_t pxTaskCode, const char * const pcName, const configSTACK_DEPTH_TYPE usStackDepth, void * const pvParameters, UBaseType_t uxPriority, TaskHandle_t * const pxCreatedTask, const BaseType_t xCoreID);
void __real_vTaskDelay(const TickType_t xTicksToDelay);
BaseType_t __real_xTaskGenericNotifyWait(UBaseType_t uxIndexToWaitOn, uint32_t ulBitsToClearOnEntry, uint32_t ulBitsToClearOnExit, uint32_t *pulNotificationValue, TickType_t xTicksToWait);
void __real_vPortYield(void);

BaseType_t __wrap_xTaskGenericNotify(TaskHandle_t xTaskToNotify, UBaseType_t uxIndexToNotify, uint32_t ulValue, eNotifyAction eAction, uint32_t *pulPreviousNotificationValue) {
    if(g_freeRTOS && xTaskGetCurrentTaskHandle() == g_testTaskHandle) {
        return g_freeRTOS->xTaskGenericNotify(xTaskToNotify, uxIndexToNotify, ulValue, eAction, pulPreviousNotificationValue);
    }
    return __real_xTaskGenericNotify(xTaskToNotify, uxIndexToNotify, ulValue, eAction, pulPreviousNotificationValue);
}

BaseType_t __wrap_xTaskCreatePinnedToCore(TaskFunction_t pxTaskCode, const char * const pcName, const configSTACK_DEPTH_TYPE usStackDepth, void * const pvParameters, UBaseType_t uxPriority, TaskHandle_t * const pxCreatedTask, const BaseType_t xCoreID) {
    if(g_freeRTOS && xTaskGetCurrentTaskHandle() == g_testTaskHandle) {
        return g_freeRTOS->xTaskCreatePinnedToCore(pxTaskCode, pcName, usStackDepth, pvParameters, uxPriority, pxCreatedTask, xCoreID);
    }
    return __real_xTaskCreatePinnedToCore(pxTaskCode, pcName, usStackDepth, pvParameters, uxPriority, pxCreatedTask, xCoreID);
}

void __wrap_vTaskDelay(const TickType_t xTicksToDelay) {
    if(g_freeRTOS && xTaskGetCurrentTaskHandle() == g_testTaskHandle) {
        g_freeRTOS->vTaskDelay(xTicksToDelay);
    } else {
        __real_vTaskDelay(xTicksToDelay);
    }
}

BaseType_t __wrap_xTaskGenericNotifyWait(UBaseType_t uxIndexToWaitOn, uint32_t ulBitsToClearOnEntry, uint32_t ulBitsToClearOnExit, uint32_t *pulNotificationValue, TickType_t xTicksToWait) {
    if(g_freeRTOS && xTaskGetCurrentTaskHandle() == g_testTaskHandle) {
        return g_freeRTOS->xTaskGenericNotifyWait(uxIndexToWaitOn, ulBitsToClearOnEntry, ulBitsToClearOnExit, pulNotificationValue, xTicksToWait);
    }
    return __real_xTaskGenericNotifyWait(uxIndexToWaitOn, ulBitsToClearOnEntry, ulBitsToClearOnExit, pulNotificationValue, xTicksToWait);
}

void __wrap_vPortYield(void) {
    if (g_freeRTOS && xTaskGetCurrentTaskHandle() == g_testTaskHandle) {
        g_freeRTOS->myTaskYield();
        return; 
    }
    __real_vPortYield();
}
}

void dummyFunction( Mission<TaskHandle_t, EventGroup<EventGroupHandle_t>, fromParentEvent, fromChildEvent>::Context &ctx , void * arg){
    while ( !ctx.stopRequested() ){
        std::cout << "doing something ..." << std::endl ;
    }
    std::cout << "stopRequested() called , exiting dummyFunction" << std::endl ;

}

class FREERTOSTest : public ::testing::Test {
protected:
    MockFreeRTOS rtosMock;
    Mission<TaskHandle_t, EventGroup<EventGroupHandle_t>, fromParentEvent, fromChildEvent> dummyTask{ dummyFunction, nullptr, 2048, 5 };

    void SetUp() override {
        g_freeRTOS = &rtosMock;
        
        g_testTaskHandle = xTaskGetCurrentTaskHandle(); 
        
        dummyTask.taskHandle = (TaskHandle_t)1;
    }

    void TearDown() override {
        g_freeRTOS = nullptr;
    }
    void setTaskRunning(bool state) {
        dummyTask.taskRunning = state;
    }
    void setJoinable(bool state) {
        dummyTask.joinable = state;
    }
    bool isJoinable() { return dummyTask.joinable; }
    // Leaves the Mission as never started, so its destructor doesn't wait for a task.
    void resetTask() {
        setTaskRunning(false);
        setJoinable(false);
    }
    // Child's view of dummyTask (private member - the fixture is a friend of Mission).
    Mission<TaskHandle_t, EventGroup<EventGroupHandle_t>, fromParentEvent, fromChildEvent>::Context &ctx() { return dummyTask.ctx; }
    EventGroupHandle_t fromChildHandle() { return dummyTask.fromChildEvents.handle(); }

    // Child's mailbox (TCB notification) bit names.
    static uint32_t stopBits()   { return Mission<TaskHandle_t, EventGroup<EventGroupHandle_t>, fromParentEvent, fromChildEvent>::fromParentEvent::stop.bits; }
    static uint32_t pauseBits()  { return Mission<TaskHandle_t, EventGroup<EventGroupHandle_t>, fromParentEvent, fromChildEvent>::fromParentEvent::pause.bits; }
    static uint32_t resumeBits() { return Mission<TaskHandle_t, EventGroup<EventGroupHandle_t>, fromParentEvent, fromChildEvent>::fromParentEvent::resume.bits; }
    // Parent's mailbox (event group) bit names.
    static uint32_t finishedBit()   { return Mission<TaskHandle_t, EventGroup<EventGroupHandle_t>, fromParentEvent, fromChildEvent>::fromChildEvent::finished.bits; }
    static uint32_t fromChildFreeBits(){ return Mission<TaskHandle_t, EventGroup<EventGroupHandle_t>, fromParentEvent, fromChildEvent>::fromChildEvent::freeSpace.bits; }

    // Sets the (private) task handle of any Mission specialization - the fixture is its friend.
    template< class M > static void setTaskHandle( M &mission , TaskHandle_t handle ) { mission.taskHandle = handle ; }

    // Raw bits -> typed events (the API takes the layout types, not uint32_t).
    static Mission<TaskHandle_t, EventGroup<EventGroupHandle_t>, fromParentEvent, fromChildEvent>::fromParentEvent toChild( uint32_t raw )  { return Mission<TaskHandle_t, EventGroup<EventGroupHandle_t>, fromParentEvent, fromChildEvent>::fromParentEvent{ raw }; }
    static Mission<TaskHandle_t, EventGroup<EventGroupHandle_t>, fromParentEvent, fromChildEvent>::fromChildEvent toParent( uint32_t raw ) { return Mission<TaskHandle_t, EventGroup<EventGroupHandle_t>, fromParentEvent, fromChildEvent>::fromChildEvent{ raw }; }
};
using  FREERTOS_notify_test = FREERTOSTest ; 
using  FREERTOS_requestStop_test = FREERTOSTest ; 
using  FREERTOS_join_test = FREERTOSTest ; 
using  FREERTOS_start_test = FREERTOSTest ; 
using  FREERTOS_stopRequested_test = FREERTOSTest ; 
using  FREERTOS_waitForNotify_test = FREERTOSTest ;
using  FREERTOS_waitMs_test = FREERTOSTest ;
using  FREERTOS_parentMailbox_test = FREERTOSTest ;

using testing::_; 
using ::testing::Return;
using ::testing::DoAll;
using ::testing::SetArgPointee;

TEST_F(FREERTOS_notify_test, ReturnsTrueWhenNotifySucceeds) {
    EXPECT_CALL(rtosMock, xTaskGenericNotify(testing::_, testing::_, testing::_, eSetBits, testing::_))
        .Times(1)
        .WillOnce(testing::Return(pdPASS)); 

    bool result = dummyTask.notify(toChild(0x01));

    EXPECT_TRUE(result);
}


TEST_F(FREERTOS_notify_test, ReturnsFalseWhenNotifyFails) {
    EXPECT_CALL(rtosMock, xTaskGenericNotify(testing::_, testing::_, testing::_, eSetBits, testing::_))
        .Times(1)
        .WillOnce(testing::Return(0)); 

    bool result = dummyTask.notify(toChild(0x01));

    EXPECT_FALSE(result);
}
/*
bool Mission<TaskHandle_t>::notify( const uint32_t message )   {
    auto result = xTaskNotify( taskHandle , message , eSetBits ) ;
    if ( result != pdPASS) return false ; 
    return true ;
}*/
TEST_F( FREERTOS_requestStop_test , notifiedSuccess){
    // Wysyłany jest dokładnie bit stop z unii event.
    EXPECT_CALL( rtosMock , xTaskGenericNotify( testing::_, testing::_, stopBits(), eSetBits, testing::_ )).Times(1).WillOnce( testing::Return(pdPASS));
    
    auto result = dummyTask.requestStop() ; 
    EXPECT_TRUE( result ) ;
}

TEST_F( FREERTOS_requestStop_test , notifiedNOTSuccess){
    EXPECT_CALL( rtosMock , xTaskGenericNotify( testing::_, testing::_, testing::_, eSetBits, testing::_ )).Times(1).WillOnce( testing::Return(pdFAIL));
    
    auto result = dummyTask.requestStop() ; 
    EXPECT_FALSE( result ) ;
}
/*
bool Mission<TaskHandle_t>::requestStop()  {
    auto result = xTaskNotify( taskHandle , stopBit , eSetBits  ) ;
    if ( result != pdPASS) return false ; 
    return true ;
}*/

TEST_F( FREERTOS_join_test , happyPath){
    setTaskRunning( true ) ;
    setJoinable( true ) ;

    // join() wysyła stop do dziecka...
    EXPECT_CALL(rtosMock, xTaskGenericNotify(testing::_, testing::_, stopBits(), eSetBits, testing::_))
        .WillOnce(testing::Return( pdPASS )); 

    // ...i czeka na bit `finished` w skrzynce rodzica (task już się zakończył).
    xEventGroupSetBits( fromChildHandle() , finishedBit() ) ;

    EXPECT_TRUE( dummyTask.join( 0 ) );
    EXPECT_FALSE( isJoinable() ) ;

    resetTask() ;
}

TEST_F( FREERTOS_join_test , requestStopFAIL){
    setTaskRunning( true ) ;
    setJoinable( true ) ;

    EXPECT_CALL(rtosMock, xTaskGenericNotify(testing::_, testing::_, testing::_, testing::_, testing::_))
        .WillOnce(testing::Return( pdFAIL )); 

    EXPECT_FALSE( dummyTask.join() );

    resetTask() ;
}

TEST_F( FREERTOS_join_test , neverStartedReturnsImmediately){
    EXPECT_CALL(rtosMock, xTaskGenericNotify(_, _, _, _, _)).Times(0);
    EXPECT_TRUE( dummyTask.join( 0 ) );
}

TEST_F( FREERTOS_join_test , timesOutWithoutFinished){
    // Task już nie działa (bez stop), ale `finished` jeszcze nie przyszło.
    setJoinable( true ) ;
    EXPECT_CALL(rtosMock, xTaskGenericNotify(_, _, _, _, _)).Times(0);

    EXPECT_FALSE( dummyTask.join( 0 ) );

    resetTask() ;
}
/*
bool Mission<TaskHandle_t>::join(){
    if ( !taskRunning ) return true ;
    if ( !requestStop() ) return false ;
    while ( taskRunning ){ taskYIELD(); }
    return true  ;
}
*/
TEST_F( FREERTOS_start_test, happyPath ){
    // Trampolina _trampolineTask musi dostać wskaźnik na Mission (this), nie na arg użytkownika.
    EXPECT_CALL( rtosMock , xTaskCreatePinnedToCore( _  , _ , _ , static_cast<void*>( &dummyTask ) , _ , _ , _))
        .Times(1).WillOnce( testing::Return( pdPASS));
    EXPECT_TRUE( dummyTask.start() ) ;
    // Flaga ustawiana przed utworzeniem taska - join() zaraz po start() nie przegapi taska.
    EXPECT_TRUE( dummyTask.isRunning() ) ;

    resetTask() ; // mock nie uruchomił taska - nie pozwól destruktorowi czekać
}

TEST_F( FREERTOS_start_test, clearsFinishedFromPreviousRun ){
    xEventGroupSetBits( fromChildHandle() , finishedBit() ) ;
    EXPECT_CALL( rtosMock , xTaskCreatePinnedToCore( _  , _ , _ , _ , _ , _ , _)).WillOnce( testing::Return( pdPASS));

    EXPECT_TRUE( dummyTask.start() ) ;
    EXPECT_EQ( xEventGroupGetBits( fromChildHandle() ) & finishedBit() , 0u ) ;

    resetTask() ;
}

TEST_F( FREERTOS_start_test, xTaskCreateFAIL ){
    EXPECT_CALL( rtosMock , xTaskCreatePinnedToCore( _  , _ , _ , _ , _ , _ , _)).Times(1).WillOnce( testing::Return( pdFAIL ));
    EXPECT_FALSE( dummyTask.start() ) ;
    EXPECT_FALSE( dummyTask.isRunning() ) ;
    EXPECT_FALSE( isJoinable() ) ;
}

TEST_F( FREERTOS_start_test, nullTaskFunctionFails ){
    Mission<TaskHandle_t, EventGroup<EventGroupHandle_t>, fromParentEvent, fromChildEvent> emptyTask{ nullptr, nullptr, 2048, 5 };
    EXPECT_CALL( rtosMock , xTaskCreatePinnedToCore( _  , _ , _ , _ , _ , _ , _)).Times(0);
    EXPECT_FALSE( emptyTask.start() ) ;
}

using FREERTOS_event_test = FREERTOSTest ;

TEST_F( FREERTOS_event_test, flagsAreDistinctNonZeroMasks ){
    EXPECT_NE( stopBits() , 0u ) ;
    EXPECT_NE( pauseBits() , 0u ) ;
    EXPECT_NE( resumeBits() , 0u ) ;
    EXPECT_EQ( stopBits() & pauseBits() , 0u ) ;
    EXPECT_EQ( stopBits() & resumeBits() , 0u ) ;
    EXPECT_EQ( pauseBits() & resumeBits() , 0u ) ;
}

TEST_F( FREERTOS_event_test, reservedBitsAreTheLastThree ){
    // Pierwsze 29 bitów (freeSpace) wolne dla użytkownika, ostatnie 3 zajęte przez Mission.
    const uint32_t reserved = stopBits() | pauseBits() | resumeBits() ;
    EXPECT_EQ( reserved , ~( ( 1u << 29 ) - 1u ) ) ;
}

TEST_F( FREERTOS_event_test, parentMailboxLayout ){
    // 23 bity dla dziecka, `finished` zaraz nad nimi, górne 8 bitów zostaje FreeRTOS.
    EXPECT_EQ( fromChildFreeBits() , ( 1u << 23 ) - 1u ) ;
    EXPECT_EQ( finishedBit() , 1u << 23 ) ;
}

// ------------------------------------------------------------ skrzynka rodzica (event group)

TEST_F( FREERTOS_parentMailbox_test, notifyParentThenWaitForChild ){
    EXPECT_TRUE( ctx().notifyParent( toParent( 1u << 3 ) ) ) ;
    EXPECT_TRUE( dummyTask.waitForChild( toParent( 1u << 3 ) , 0 ) ) ;
    // odebrane bity są czyszczone
    EXPECT_FALSE( dummyTask.waitForChild( toParent( 1u << 3 ) , 0 ) ) ;
}

TEST_F( FREERTOS_parentMailbox_test, waitForChildTimesOutWithoutBits ){
    EXPECT_FALSE( dummyTask.waitForChild( toParent( 1u << 2 ) , 0 ) ) ;
}

TEST_F( FREERTOS_parentMailbox_test, checkChildReturnsAndClears ){
    ctx().notifyParent( toParent( ( 1u << 1 ) | ( 1u << 2 ) ) ) ;
    EXPECT_EQ( dummyTask.checkChild().bits , ( 1u << 1 ) | ( 1u << 2 ) ) ;
    EXPECT_EQ( dummyTask.checkChild().bits , 0u ) ;
}

TEST_F( FREERTOS_parentMailbox_test, childCantSetReservedBits ){
    // `finished` i bity FreeRTOS są poza zasięgiem dziecka.
    EXPECT_FALSE( ctx().notifyParent( toParent( finishedBit() ) ) ) ;
    EXPECT_FALSE( ctx().notifyParent( toParent( 1u << 30 ) ) ) ;
    EXPECT_EQ( xEventGroupGetBits( fromChildHandle() ) , 0u ) ;
    EXPECT_FALSE( dummyTask.waitForChild( toParent( finishedBit() ) , 0 ) ) ;
}
/*
bool Mission<TaskHandle_t>::start() {
    auto result  = xTaskCreate( task , "task" , stackSize , arg  , priority , &taskHandle ) ;
    if ( !pdPASS ) return false ; 
    return true; 
} 
*/
TEST_F( FREERTOS_stopRequested_test , noNotificationAvaiable ){
    
    EXPECT_CALL(rtosMock, xTaskGenericNotifyWait(_, _, _, _, _))
        .WillOnce(Return(pdFAIL));

    EXPECT_FALSE( ctx().stopRequested() );
}

TEST_F( FREERTOS_stopRequested_test , incorrectSignal ){
    
    uint32_t incorrectSignal = 0x00; 

    EXPECT_CALL(rtosMock, xTaskGenericNotifyWait(_, _, _, _, _))
        .WillOnce(DoAll(
            SetArgPointee<3>(incorrectSignal), 
            Return(pdPASS)               
        ));

    EXPECT_FALSE( ctx().stopRequested() );
}
TEST_F( FREERTOS_stopRequested_test , happyPath ){
    
    EXPECT_CALL(rtosMock, xTaskGenericNotifyWait(_, _, _, _, _))
        .WillOnce(DoAll(
            SetArgPointee<3>( stopBits() ),
            Return(pdPASS)                           
        ));

    EXPECT_TRUE( ctx().stopRequested() );
}
/*
bool Mission<TaskHandle_t>::stopRequested(   ){
    uint32_t result { 0 } ;
    if ( !xTaskNotifyWait( 0 , stopBit ,  &result , 0  )) return false ;
    if ( result & stopBitMask ) return true ;
    return false ;
}
bool Mission<TaskHandle_t>::waitForNotify( const uint32_t waitBitMask , const uint32_t p_delay ){
    uint32_t result { 0 } ;
    auto delay = ( p_delay == MAX_DELAY ) ? (  portMAX_DELAY ) : pdMS_TO_TICKS( p_delay ) ;
    if ( !xTaskNotifyWait( 0 ,  waitBitMask , &result , delay )) return false ;

    if ( result & waitBitMask )  return true ;

    return false  ;

}

void Mission<TaskHandle_t>::waitMs( const uint32_t ms ) {
    vTaskDelay( pdMS_TO_TICKS( ms ) ) ;
}

*/

TEST_F(FREERTOS_waitForNotify_test, returnsFalseOnTimeout) {
    EXPECT_CALL(rtosMock, xTaskGenericNotifyWait(_, _, _, _, _))
        .WillOnce(Return(pdFAIL));

    EXPECT_FALSE( ctx().waitForNotify(toChild(0x01), 1000) );
}

TEST_F(FREERTOS_waitForNotify_test, returnsFalseOnIncorrectBit) {
    uint32_t expectedBit = 0x01;
    uint32_t receivedBit = 0x02;

    EXPECT_CALL(rtosMock, xTaskGenericNotifyWait(_, _, _, _, _))
        .WillOnce(DoAll(
            SetArgPointee<3>(receivedBit), 
            Return(pdPASS)                 
        ));

    EXPECT_FALSE( ctx().waitForNotify(toChild(expectedBit), 1000) );
}

TEST_F(FREERTOS_waitForNotify_test, returnsTrueOnCorrectBit) {
    uint32_t expectedBit = 0x08;
    
    EXPECT_CALL(rtosMock, xTaskGenericNotifyWait(_, _, _, _, _))
        .WillOnce(DoAll(
            SetArgPointee<3>(expectedBit),
            Return(pdPASS)
        ));

    EXPECT_TRUE( ctx().waitForNotify(toChild(expectedBit), 1000) );
}

TEST_F(FREERTOS_waitMs_test, callsVTaskDelayWithCorrectTicks) {
    uint32_t msToWait = 500;
    TickType_t expectedTicks = pdMS_TO_TICKS(msToWait);

    EXPECT_CALL(rtosMock, vTaskDelay(expectedTicks))
        .Times(1);

    dummyTask.waitMS(msToWait);
}


// ------------------------------------------------------------ własne układy bitów (parametry szablonu)

namespace {
struct NoStopEvent : BitMask< NoStopEvent > {
    using BitMask::BitMask ;
    static const NoStopEvent other ;
};
inline constexpr NoStopEvent NoStopEvent::other { 1u } ;

struct NoFinishedEvent : BitMask< NoFinishedEvent > {
    using BitMask::BitMask ;
    static const NoFinishedEvent reserved ;
};
inline constexpr NoFinishedEvent NoFinishedEvent::reserved { 0xFF000000u } ;

// `finished` w bitach zarezerwowanych przez FreeRTOS - odrzucone w czasie kompilacji.
struct FinishedInReservedEvent : BitMask< FinishedInReservedEvent > {
    using BitMask::BitMask ;
    static const FinishedInReservedEvent finished , reserved ;
};
inline constexpr FinishedInReservedEvent FinishedInReservedEvent::finished         { 1u << 24 } ;
inline constexpr FinishedInReservedEvent FinishedInReservedEvent::reserved { 0xFF000000u } ;

// Ma `stop`, ale nie dziedziczy po BitMask.
struct NotABitMask {
    uint32_t bits ;
    static const NotABitMask stop ;
};
inline constexpr NotABitMask NotABitMask::stop { 1u } ;
}

static_assert(  FromParentEventLayout< fromParentEvent > ) ;
static_assert(  FromParentEventLayout< NemaFromParentEvent > ) ;
static_assert(  FromChildEventLayout< fromChildEvent > ) ;
static_assert( !FromParentEventLayout< uint32_t > ) ;
static_assert( !FromParentEventLayout< NoStopEvent > ) ;
static_assert( !FromChildEventLayout< NoFinishedEvent > ) ;
static_assert( !FromChildEventLayout< fromParentEvent > ) ;
static_assert( !FromChildEventLayout< FinishedInReservedEvent > ) ;
static_assert( !FromParentEventLayout< NotABitMask > ) ;

// Operatory BitMask są constexpr.
static_assert( ( fromParentEvent::pause | fromParentEvent::resume ).bits == 0xC0000000u ) ;
static_assert( ( fromParentEvent::pause & fromParentEvent::resume ) == fromParentEvent{} ) ;
static_assert( static_cast< bool >( fromParentEvent::stop ) ) ;

TEST_F( FREERTOS_event_test, customLayoutRequestStopSendsItsStopBit ){
    // Własny układ: `stop` w innym miejscu niż w domyślnym - Mission bierze go z podanego typu.
    Mission< TaskHandle_t , EventGroup< EventGroupHandle_t > , NemaFromParentEvent , fromChildEvent > nemaTask{ nullptr , nullptr , 2048 , 5 } ;
    setTaskHandle( nemaTask , (TaskHandle_t)1 ) ;

    EXPECT_CALL( rtosMock , xTaskGenericNotify( _ , _ , NemaFromParentEvent::stop.bits , eSetBits , _ ) ).WillOnce( Return( pdPASS ) ) ;

    EXPECT_TRUE( nemaTask.requestStop() ) ;
}
