#pragma once
#include <Arduino.h>

// =============================================================================
//  LionTask — a tiny cooperative (run-to-completion) task scheduler for
//  ESP8266, ESP32 and classic AVR. You pump it from loop(); every task runs to
//  completion on the main context — there is NO preemption and NO stack per
//  task, so a task that blocks blocks everything.
//
//  On ESP32 you normally want real FreeRTOS tasks (LionRtosTask). But running
//  this scheduler there is a legitimate choice, not a mistake: a codebase ported
//  from ESP8266 keeps its single-threaded assumptions — one shared network
//  client, unguarded shared state, handlers that touch anything — and those hold
//  only while everything runs in one task. Preemption is easy to switch on and
//  very hard to make safe after the fact, so porting first and moving individual
//  blocking operations into worker tasks later is the safer order.
//
//  Contract — read before using:
//   * Identity by pointer. Each task registers itself (by `this`) into a shared
//     static list in its constructor and removes itself in its destructor.
//     Therefore tasks are NON-COPYABLE (copy ctor / assignment are = delete) —
//     create each task once, as a global/static or via `new`, and never copy it.
//   * Lifetime. A heap task may `delete this` from its own TaskBody() (that is
//     exactly what a one-shot LionSimpleTask does); a stack/global task must
//     outlive the last LionTask::Loop()/Yield() call that can reach it.
//   * Cooperation. Keep each TaskBody() short. Critical tasks additionally run
//     during LionTask::Yield()/Delay(), so keep those especially short.
//   * Scheduling. By default ONE regular task runs per Loop() call (round-robin
//     fairness); critical tasks all run every Loop() and every Yield(). Comment
//     out EXECUTE_SINGLE_TASK_PER_LOOP below to run every due regular task.
//   * Not reentrant / not thread-safe. Create and pump tasks from one context.
//
//  Depends on LionArray (leva/LionArray) for its internal task registry.
//  LionSimpleTask (run a lambda without subclassing) needs std::function and is
//  therefore only available where <functional> exists (ESP); on classic AVR it
//  is compiled out — use a Lion*Task subclass instead.
// =============================================================================

#define LION_TASKS
//#define TRACK_CRITICAL_TIMES    50
// Trying to avoid situation with "stopped" tasks after millis counter reset
// Use signed subtraction for overflow-safe time comparison
#define USE_SIGNED_OVERFLOW_CHECK
//#define DETECT_MILLIS_OVERFLOW
#define MAX_STALE_MS    60000
// Only one regular task per loop
#define EXECUTE_SINGLE_TASK_PER_LOOP

class LionTask
{
public:
#ifdef __AVR__
    static const int MaxName = 3;
#else
    static const int MaxName = 7;
#endif
protected:
    char name_[MaxName+1];
    uint32_t _nextExecutionTime = 0;
public:
    static void Setup();
    static void Loop();
    // Call from inside a long operation that will not return to loop() for a while
    // (a chunked network read, a scan over many files). Runs the critical tasks AND
    // feeds the watchdog (ESP8266) / hands the CPU to other FreeRTOS tasks (ESP32),
    // so it is a safe platform-neutral replacement for a direct ESP.wdtFeed().
    static void Yield();
    static void Delay(uint32_t ms);
    static int TaskNumber();
    static void DebugDump();
#ifndef __AVR__
    // Returns a String (heap-allocating); excluded on classic AVR where String
    // churn fragments the tiny heap. Use DebugDump() (prints to Serial) there.
    static String GetDebugDump();
#endif

    const char *Name() {return name_;}

    inline void ExecuteNow()
    {
        ExecuteInMs(0);
    }

    // Non-copyable: a task is registered in a shared list by its `this` pointer
    // (see contract above). A copy would not be registered yet its destructor
    // would still touch the list — copying is meaningless and unsafe.
    LionTask(const LionTask &) = delete;
    LionTask &operator=(const LionTask &) = delete;

protected:
    LionTask(const __FlashStringHelper *name = NULL, bool critical = false);
    LionTask(const char *name, bool critical = false);
    LionTask(const String &name, bool critical = false);
    virtual ~LionTask();

    inline void TaskTimer(uint32_t microsec) { ExecuteInMs(microsec/1000l); }; // To reduce ifdefs
    inline void ExecuteInMs(uint32_t ms) {
        if (!(_nextExecutionTime = millis() + ms))
            _nextExecutionTime = 1; // It can happen that overflow lead to zero, effectively turning off timer. Avoid it.
    }
    inline void TaskStop() { _nextExecutionTime = 0; }
    virtual void TaskBody() = 0;
private:
    static bool ExecuteIfNeed(LionTask *t, uint32_t now);
    void FinishSetup(bool isCritical = false);
};

// Critiacl task. Will be called during "yield" operations also.
class LionCriticalTask: public LionTask
{
protected:
    uint16_t delay_;
public:
    LionCriticalTask(const __FlashStringHelper *name, uint32_t delay): LionTask(name, true)
    {
        delay_ = delay;
        ExecuteInMs(delay_);
    }
    LionCriticalTask(const String &name, uint32_t delay): LionTask(name, true)
    {
        delay_ = delay;
        ExecuteInMs(delay_);
    }
protected:
    virtual void TaskBody()
    {
#ifdef TRACK_CRITICAL_TIMES
        uint32_t start = millis();
#endif
        TaskInnerBody();
#ifdef TRACK_CRITICAL_TIMES
        uint32_t take = millis() - start;
        if (take > TRACK_CRITICAL_TIMES)
#ifdef __AVR__
        {   // Classic AVR's Serial (Print) has no printf/printf_P.
            Serial.print(F("!!! Critical task "));
            Serial.print(name_);
            Serial.print(F(" took "));
            Serial.print(take);
            Serial.println(F(" ms"));
        }
#else
            Serial.printf_P(PSTR("!!! Critical task %s took %lu ms\n"), name_, take);
#endif
#endif
        ExecuteInMs(delay_);
    }
    virtual void TaskInnerBody() = 0;
};

// Executes each N ms
class LionTimerTask: public LionTask
{
protected:
    uint32_t delay_;
public:
    LionTimerTask(const __FlashStringHelper *name, uint32_t delay): LionTask(name)
    {
        delay_ = delay;
        ExecuteInMs(delay_);
    }
    LionTimerTask(const String &name, uint32_t delay): LionTask(name)
    {
        delay_ = delay;
        ExecuteInMs(delay_);
    }

protected:
    virtual void TaskBody()
    {
        TaskInnerBody();
        ExecuteInMs(delay_);
    }
    virtual void TaskInnerBody() = 0;
};

// As LionTimerTask but can handle only delays up to 65s => 2 bytes economy per task
class LionShortTimerTask: public LionTask
{
protected:
    uint16_t delay_;
public:
    LionShortTimerTask(const __FlashStringHelper *name, uint16_t delay): LionTask(name)
    {
        delay_ = delay;
        ExecuteInMs(delay_);
    }
    LionShortTimerTask(const String &name, uint16_t delay): LionTask(name)
    {
        delay_ = delay;
        ExecuteInMs(delay_);
    }

protected:
    virtual void TaskBody()
    {
        TaskInnerBody();
        ExecuteInMs(delay_);
    }
    virtual void TaskInnerBody() = 0;
};

// As LionTimerTask but can handle only delays 1-255 seconds (w/o decimals) => 1 more byte economy per task
class LionCrudeTimerTask: public LionTask
{
protected:
    uint8_t delay_;
public:
    LionCrudeTimerTask(const __FlashStringHelper *name, uint8_t delay): LionTask(name)
    {
        delay_ = delay;
        ExecuteInMs(delay_*1000ul);
    }
    LionCrudeTimerTask(const String &name, uint8_t delay): LionTask(name)
    {
        delay_ = delay;
        ExecuteInMs(delay_*1000ul);
    }

protected:
    virtual void TaskBody()
    {
        TaskInnerBody();
        ExecuteInMs(delay_*1000ul);
    }
    virtual void TaskInnerBody() = 0;
};

// Intended to execute inline, without descendant classes, like:
//   LionSimpleTask::ExecuteEachMs([]() { Serial.println("Ping"); }, 10000);
// Requires std::function (i.e. <functional>): available on ESP, not on classic
// AVR. On targets without <functional> this class is compiled out — subclass a
// Lion*Task instead.
#if __has_include(<functional>)
#include <functional>

class LionSimpleTask: public LionTask
{
private:
    bool _repeat;
    uint32_t _millis;

    std::function<void()> _task;
    LionSimpleTask(std::function<void()> task, uint32_t millis, bool repeat, const __FlashStringHelper *name): LionTask(name), _task(task)
    {
        _repeat = repeat;
        ExecuteInMs(_millis = millis);
    }

public:
    static void Execute(std::function<void()> task, uint32_t millis, const __FlashStringHelper *name = NULL)
    {
        new LionSimpleTask(task, millis, false, name);
    }
    static void ExecuteEachMs(std::function<void()> task, uint32_t millis, const __FlashStringHelper *name = NULL)
    {
        new LionSimpleTask(task, millis, true, name);
    }

private:
    virtual void TaskBody()
    {
        _task();
        if (_repeat)
            ExecuteInMs(_millis);
        else
            delete this;
    }
};
#endif // __has_include(<functional>)
