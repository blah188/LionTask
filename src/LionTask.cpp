#include "LionTask.h"
#include <Array.h>

//#define LOG_LION_TASK_TIMES        
//#define EXCLUDE_FROM_LOG "Neo"

static Array<LionTask *> tasks(5);
static Array<LionTask *> criticalTasks(1);

#ifdef EXECUTE_SINGLE_TASK_PER_LOOP
static int nextTaskIndex = 0;
#endif


void LionTask::Setup()
{
    Serial.printf_P(PSTR("Lion tasks set up, name len = %d\n"), MaxName);
}

void LionTask::DebugDump()
{
    Serial.printf_P(PSTR("%lx C: "), millis());
    for (int i = 0; i < criticalTasks.Length(); i++)
        Serial.printf_P(PSTR("%s = %lx; "), criticalTasks[i]->Name(), criticalTasks[i]->_nextExecutionTime);
    Serial.printf_P(PSTR("\nR: "));
    for (int i = 0; i < tasks.Length(); i++)
        Serial.printf_P(PSTR("%s = %lx; "), tasks[i]->Name(), tasks[i]->_nextExecutionTime);
    Serial.println();
}

String LionTask::GetDebugDump()
{
    char buf[256];
    sprintf_P(buf, PSTR("%lx C: "), millis());
    for (int i = 0; i < criticalTasks.Length(); i++)
        sprintf_P(buf+strlen(buf), PSTR("%s = %lx; "), criticalTasks[i]->Name(), criticalTasks[i]->_nextExecutionTime);
    strcat_P(buf+strlen(buf), PSTR("R: "));
    for (int i = 0; i < tasks.Length(); i++)
        sprintf_P(buf+strlen(buf), PSTR("%s = %lx; "), tasks[i]->Name(), tasks[i]->_nextExecutionTime);
    return String(buf);
}

bool LionTask::ExecuteIfNeed(LionTask *t, uint32_t now)
{
#ifdef USE_SIGNED_OVERFLOW_CHECK
    // Use signed subtraction to correctly handle millis() overflow
    // This works because: if now >= _nextExecutionTime, (now - _nextExecutionTime) >= 0
    // If now < _nextExecutionTime (including overflow case), result is negative
    if (t->_nextExecutionTime != 0 && (int32_t)(now - t->_nextExecutionTime) >= 0) // Execute!
#else
    if (t->_nextExecutionTime != 0 && (now >= t->_nextExecutionTime
#ifdef DETECT_MILLIS_OVERFLOW
        // If now is quite small (was probably reset recently), exectute also task near to end uint32 border
        || (now <= MAX_STALE_MS && (t->_nextExecutionTime + MAX_STALE_MS) < t->_nextExecutionTime)
#endif
    )) // Execute!
#endif
    {
#ifdef LOG_LION_TASK_TIMES
        auto start =  millis();
#ifdef EXCLUDE_FROM_LOG        
        if (strcmp(t->Name(), EXCLUDE_FROM_LOG))
#endif
            ComPort.print_P(PSTR(">%s:%lu"), t->Name(), start);
#endif
        t->TaskBody();
#ifdef LOG_LION_TASK_TIMES        
        auto len = millis() - start;
#ifdef EXCLUDE_FROM_LOG        
        if (strcmp(t->Name(), EXCLUDE_FROM_LOG))
#endif
            ComPort.print_P(PSTR("<%s:%lu\n"), t->Name(), len);
#endif
        return true;
    }
    return false;
}

void LionTask::Loop()
{
    auto now = millis();
    for (int i = 0; i < criticalTasks.Length(); i++)
    {
        ExecuteIfNeed(criticalTasks[i], now);
#ifdef ESP8266        
        ESP.wdtFeed();
#endif        
    }
#ifdef EXECUTE_SINGLE_TASK_PER_LOOP
    for (int i = 0; i < tasks.Length(); i++)
    {
        if (nextTaskIndex >= tasks.Length())
            nextTaskIndex = 0;
        bool executed = ExecuteIfNeed(tasks[nextTaskIndex], now);
        nextTaskIndex++;
        if (executed) // Only one task per loop
            return;
    } 
    // Checked all, no need to execute
#else
    for (int i = 0; i < tasks.Length(); i++)
    {
        ExecuteIfNeed(tasks[i], now);
        ESP.wdtFeed();
    }
#endif
}

void LionTask::Yield()
{
   auto now = millis();
   for (int i = 0; i < criticalTasks.Length(); i++)
        ExecuteIfNeed(criticalTasks[i], now);
}

void LionTask::Delay(uint32_t ms)
{
    uint32_t start = millis();
    while ((int32_t)(millis() - start) < (int32_t)ms)
        Yield();
}

LionTask::LionTask(const __FlashStringHelper *name, bool critical)
{
    if (name)
        strncpy_P(name_, (const char *)name, MaxName);
    else
        sprintf_P(name_, PSTR("#%d"), tasks.Length()+1);
    FinishSetup(critical);
}

LionTask::LionTask(const char *name, bool critical)
{
    strncpy(name_, name, MaxName);
    FinishSetup(critical);
}

LionTask::LionTask(const String &name, bool critical)
{
    strncpy(name_, name.c_str(), MaxName);
    FinishSetup(critical);
}

void LionTask::FinishSetup(bool critical)
{
    name_[MaxName] = 0;
    if (critical)
        criticalTasks += this;
    else
        tasks += this;
    Serial.printf_P(PSTR("Created Lion task %s[%d]%c - %d bytes each\n"), name_, criticalTasks.Length() + tasks.Length()-1, critical?'C':' ', sizeof(LionTask)+sizeof(LionTask*));
}

LionTask::~LionTask()
{
    int idx = tasks.Find(this);
    if (idx >= 0) // For sure
    {
        tasks.Remove(idx);
    }
}

int LionTask::TaskNumber()
{
    return tasks.Length();
}


