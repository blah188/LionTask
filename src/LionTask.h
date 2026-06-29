#pragma once
#include <nonstd.h>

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
    static void Yield();
    static void Delay(uint32_t ms);
    static int TaskNumber();
    static void DebugDump();
    static String GetDebugDump();

    const char *Name() {return name_;}

    inline void ExecuteNow()
    {
        ExecuteInMs(0);
    }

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
#ifdef ESP8266
            Serial.printf_P(PSTR("!!! Critical task %s taked %lu ms\n"), name_, take);
#else
            Serial.printf(F("!!! Critical task %s taked %lu ms\n"), name_, take);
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

// Intended to executa inline, without descendant classes, like:
// LionSimpleTask::ExecuteEachMs([]() { Serial.printlb("Ping"); }, 10000);
class LionSimpleTask: public LionTask
{
private:
    bool _repeat;
    uint32_t _millis;

    nonstd::function<void()> _task;
    LionSimpleTask(nonstd::function<void()> task, uint32_t millis, bool repeat, const __FlashStringHelper *name): LionTask(name), _task(task)
    {
        _repeat = repeat;
        ExecuteInMs(_millis = millis);
    }

public:
    static void Execute(nonstd::function<void()> task, uint32_t millis, const __FlashStringHelper *name = NULL)
    {
        new LionSimpleTask(task, millis, false, name);
    }
    static void ExecuteEachMs(nonstd::function<void()> task, uint32_t millis, const __FlashStringHelper *name = NULL)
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

