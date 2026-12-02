#pragma once

#include <cstdint>
#include "../../../main/ConceptsConfig.hpp" 




#include "etl/optional.h"
#include "cstdint"
#include "BitMask.hpp"
//#include "Mission.hpp"

struct message_t{
    uint8_t dataRelayStart : 1 { 0 } ;
    uint8_t dataRelayLoopON : 1 { 0 }   ; 
    uint8_t plannerStart : 1 {0 } ;
    uint8_t plannerLoopON : 1 { 0 } ;
    uint8_t plannersQueueFull : 1  { 0 }  ; 
    
};
inline message_t message{};

typedef enum {
    ERR = - 1 , 
    OK 
}err_code_t;

// Parent -> child bits of Nema's task (Mission layout): Nema's own named bit + bits Mission needs.
struct NemaFromParentEvent : BitMask< NemaFromParentEvent > {
    using BitMask::BitMask ;
    static const NemaFromParentEvent plannersQueueFull , freeSpace , stop , pause , resume ;
};
inline constexpr NemaFromParentEvent NemaFromParentEvent::plannersQueueFull { 1u << 0 } ;
inline constexpr NemaFromParentEvent NemaFromParentEvent::freeSpace         { 0x1FFFFFFEu } ;
inline constexpr NemaFromParentEvent NemaFromParentEvent::stop              { 1u << 29 } ;
inline constexpr NemaFromParentEvent NemaFromParentEvent::pause             { 1u << 30 } ;
inline constexpr NemaFromParentEvent NemaFromParentEvent::resume            { 1u << 31 } ;


template < PlannerConcept Planner , StepperConcept Stepper , TaskConcept Task > 
    requires requires { { Task::fromParentEvent::plannersQueueFull } -> std::same_as< const typename Task::fromParentEvent& > ; }
class Nema  
{
public:
    friend class NemaTesting ;

    static constexpr uint32_t DEFAULT_STACK_SIZE { 2048 } ;
    static constexpr uint32_t DEFAULT_PRIORITY   { 4 } ;

    Nema( int8_t stepPin , int8_t dirPin , Planner &p_scurve , Stepper &p_stepper ,
          uint32_t stackSize = DEFAULT_STACK_SIZE , uint32_t priority = DEFAULT_PRIORITY ):
        stepPin(stepPin) , dirPin( dirPin ), scurve( p_scurve ) , stepper( p_stepper) ,
        task( &Nema::dataRelayTask , this , stackSize , priority ){}

    // The owned task holds `this` - the object must never be copied or moved.
    // Construct it in place (e.g. etl::optional::emplace).
    Nema( const Nema & ) = delete ;
    Nema &operator=( const Nema & ) = delete ;


    bool isRunning()const  { return running ;}
    long position()   { return 0 ;}


    void move( const moveBlock_t &move  ,const  moveInfo_t flags = {}, const int wait = 0  )  { moveToCup(move, flags, wait); }
    void moveTo( const moveBlock_t &move , const moveInfo_t flags = {}, const int wait = 0   )  { moveToCup(move, flags, wait); }
    void moveToCup( const moveBlock_t &move , const moveInfo_t flags = {}, const int wait  = 0   ){
        // seperate task that moves from plannner to stepper and seperate task for planner that makes moves 
        // moveToCup  just manages whether instantly make moveo or enqu in normal manner
        // manages que position motionBlock_t
        if ( !running) return ;

        if  ( flags.enqueue ){

            scurve.enqueue( move ) ;
        }
        else{
            // TODO (MAYBE) stop engine -> do new steps 
            // rn it is sloppy bcs we only skip Planner queue which is unintuitive imo 
            // so I'd have to have direct engine steering api 49kkkkk
            scurve.stop() ;  
            if constexpr (std::same_as<decltype(scurve.calculateFrequency(move)), motionBlock_t>) {
                while ( auto motion  = scurve.calculateFrequency( move ) ){
                    stepper.enqueue( motion ) ; 
                }
            } else {
                scurve.calculateFrequency( move );
            }
            scurve.start();
        }
    }


    void update(const uint32_t blocksToUpdate = ALL)  {}
void flush(const uint32_t motionsToFlush = ALL)  {}
    bool stop()  {
        stepper.stop(); 
        scurve.stop() ;
        task.join() ;
        running = false ;
        return true ;
    }
    bool start()  {
        stepper.start();
        scurve.start() ; 
        task.start() ;

        running  = true ;

        return true; 
     }

private:

    // Task entry point stays private: only this class binds it (with `this`) to its own task.
    static void dataRelayTask( typename Task::Context &ctx , void * arg ){
        auto& instance = *static_cast< Nema* >( arg ) ;
        auto& scurve = instance.scurve ; 
        auto& stepper = instance.stepper ; 


        
        while ( ! ctx.stopRequested() ){
            
            auto queueFull =  ctx.waitForNotify( Task::fromParentEvent::plannersQueueFull , 0 ) ;

            if ( queueFull ){
                if constexpr (requires { scurve.recieve(); }) {
                    motionBlock_t motion{} ;
                    for (auto i{0} ; i < Nema::maxBuffor ; ++i){
                        motion = scurve.recieve() ; 
                        stepper.enqueue( motion ) ;
                    }
                }
                queueFull = false ;
            }
        }
    }


    static constexpr uint32_t ALL { 0u };
    static constexpr uint32_t maxBuffor { 32u } ; 

    int8_t stepPin{ 0 } ;
    int8_t dirPin{ 0 } ;

    Planner  &scurve ; 
    Stepper &stepper ;

    Task task ;  

    bool running { false } ; 

};



