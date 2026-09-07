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
#ifdef __AVR__
    // Classic AVR's Serial (Print) has no printf/printf_P.
    Serial.print(F("Lion tasks set up, name len = "));
    Serial.println(MaxName);
#else
    Serial.printf_P(PSTR("Lion tasks set up, name len = %d\n"), MaxName);
#endif
}

void LionTask::DebugDump()
{
#ifdef __AVR__
    Serial.print(millis(), HEX);
    Serial.print(F(" C: "));
    for (int i = 0; i < criticalTasks.Length(); i++)
    {
        Serial.print(criticalTasks[i]->Name());
        Serial.print(F(" = "));
        Serial.print(criticalTasks[i]->_nextExecutionTime, HEX);
        Serial.print(F("; "));
    }
    Serial.print(F("\nR: "));
    for (int i = 0; i < tasks.Length(); i++)
    {
        Serial.print(tasks[i]->Name());
        Serial.print(F(" = "));
        Serial.print(tasks[i]->_nextExecutionTime, HEX);
        Serial.print(F("; "));
    }
    Serial.println();
#else
    Serial.printf_P(PSTR("%lx C: "), millis());
    for (int i = 0; i < criticalTasks.Length(); i++)
        Serial.printf_P(PSTR("%s = %lx; "), criticalTasks[i]->Name(), criticalTasks[i]->_nextExecutionTime);
    Serial.printf_P(PSTR("\nR: "));
    for (int i = 0; i < tasks.Length(); i++)
        Serial.printf_P(PSTR("%s = %lx; "), tasks[i]->Name(), tasks[i]->_nextExecutionTime);
    Serial.println();
#endif
}

#ifndef __AVR__ // String-returning: excluded on AVR (heap fragmentation)
String LionTask::GetDebugDump()
{
    char buf[256];
    size_t pos = 0;
    // snprintf_P (works on AVR and ESP) always NUL-terminates and never writes
    // past sizeof(buf); guard pos against the truncation case (snprintf returns
    // the would-be length, which can exceed the remaining space) so buf+pos
    // never runs off the end. (Original used sprintf_P with no bounds -> a stack
    // overflow once the tasks didn't fit in 256 bytes.)
    int n = snprintf_P(buf, sizeof(buf), PSTR("%lx C: "), millis());
    pos = (n < 0 || (size_t)n >= sizeof(buf)) ? sizeof(buf) : (size_t)n;
    for (int i = 0; i < criticalTasks.Length() && pos < sizeof(buf); i++)
    {
        n = snprintf_P(buf + pos, sizeof(buf) - pos, PSTR("%s = %lx; "),
                       criticalTasks[i]->Name(), criticalTasks[i]->_nextExecutionTime);
        pos = (n < 0 || pos + (size_t)n >= sizeof(buf)) ? sizeof(buf) : pos + (size_t)n;
    }
    if (pos < sizeof(buf))
    {
        n = snprintf_P(buf + pos, sizeof(buf) - pos, PSTR("R: "));
        pos = (n < 0 || pos + (size_t)n >= sizeof(buf)) ? sizeof(buf) : pos + (size_t)n;
    }
    for (int i = 0; i < tasks.Length() && pos < sizeof(buf); i++)
    {
        n = snprintf_P(buf + pos, sizeof(buf) - pos, PSTR("%s = %lx; "),
                       tasks[i]->Name(), tasks[i]->_nextExecutionTime);
        pos = (n < 0 || pos + (size_t)n >= sizeof(buf)) ? sizeof(buf) : pos + (size_t)n;
    }
    buf[sizeof(buf) - 1] = 0; // belt-and-suspenders: ensure termination
    return String(buf);
}
#endif // !__AVR__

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
#ifdef __AVR__
        { Serial.print('>'); Serial.print(t->Name()); Serial.print(':'); Serial.print(start); }
#else
            Serial.printf_P(PSTR(">%s:%lu"), t->Name(), start);
#endif
#endif
        t->TaskBody();
#ifdef LOG_LION_TASK_TIMES
        auto len = millis() - start;
#ifdef EXCLUDE_FROM_LOG
        if (strcmp(t->Name(), EXCLUDE_FROM_LOG))
#endif
#ifdef __AVR__
        { Serial.print('<'); Serial.print(t->Name()); Serial.print(':'); Serial.println(len); }
#else
            Serial.printf_P(PSTR("<%s:%lu\n"), t->Name(), len);
#endif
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
#ifdef ESP8266
        ESP.wdtFeed();
#endif
    }
#endif
}

void LionTask::Yield()
{
   auto now = millis();
   for (int i = 0; i < criticalTasks.Length(); i++)
        ExecuteIfNeed(criticalTasks[i], now);
   // Feed the watchdog here too, not only in Loop(): Yield() is what long-running
   // code calls from *inside* an operation that will not return to loop() for a
   // while (a chunked network read, a scan over many files). Without this it was a
   // no-op whenever the sketch had no critical tasks, so callers replacing a direct
   // ESP.wdtFeed() with Yield() silently lost their watchdog feed.
#if defined(ESP8266)
   ESP.wdtFeed();
#elif defined(ESP32)
   ::yield(); // hands the CPU to other FreeRTOS tasks; the idle task feeds the TWDT
#endif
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
        snprintf_P(name_, sizeof(name_), PSTR("#%d"), tasks.Length()+1);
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
#ifdef __AVR__
    Serial.print(F("Created Lion task "));
    Serial.print(name_);
    Serial.print('[');
    Serial.print(criticalTasks.Length() + tasks.Length() - 1);
    Serial.print(']');
    Serial.print(critical ? 'C' : ' ');
    Serial.print(F(" - "));
    Serial.print((int)(sizeof(LionTask) + sizeof(LionTask*)));
    Serial.println(F(" bytes each"));
#else
    Serial.printf_P(PSTR("Created Lion task %s[%d]%c - %d bytes each\n"), name_, criticalTasks.Length() + tasks.Length()-1, critical?'C':' ', sizeof(LionTask)+sizeof(LionTask*));
#endif
}

LionTask::~LionTask()
{
    // A task lives in exactly one of the two lists (regular vs critical). The
    // original code only searched `tasks`, so destroying a critical task left a
    // dangling pointer in `criticalTasks` -> use-after-free in Loop()/Yield().
    int idx = tasks.Find(this);
    if (idx >= 0)
        tasks.Remove(idx);
    else
    {
        idx = criticalTasks.Find(this);
        if (idx >= 0)
            criticalTasks.Remove(idx);
    }
}

int LionTask::TaskNumber()
{
    return tasks.Length();
}
