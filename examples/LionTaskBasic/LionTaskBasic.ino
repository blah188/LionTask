// LionTask — basic example (ESP8266 / AVR)
//
// Cooperative scheduler: you pump LionTask::Loop() from loop(), and each task
// runs to completion on the main context (no preemption, no per-task stack).
//
//   * Blink     — a LionTimerTask: toggles the LED every 500 ms.
//   * Heartbeat — a LionTimerTask: prints to Serial every 2 s. Works on every
//                 target (ESP and classic AVR), so the serial console always
//                 shows the scheduler is alive.
//   * Stat      — a periodic lambda via LionSimpleTask. ESP only (needs
//                 std::function); compiled out on classic AVR.

#include <LionTask.h>

#ifndef LED_BUILTIN
#define LED_BUILTIN 2
#endif

// Subclass a timer task and override TaskInnerBody(). The framework re-arms it
// every `delay` ms after each run.
class Blink : public LionTimerTask
{
public:
    Blink() : LionTimerTask(F("Blink"), 500) {}

protected:
    void TaskInnerBody() override
    {
        digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN));
    }
};

// A printing task — portable across AVR and ESP (no std::function needed).
class Heartbeat : public LionTimerTask
{
public:
    Heartbeat() : LionTimerTask(F("HB"), 2000) {}

protected:
    void TaskInnerBody() override
    {
        Serial.print(F("heartbeat — tasks running: "));
        Serial.println(LionTask::TaskNumber());
    }
};

Blink blink;
Heartbeat heartbeat;

void setup()
{
    Serial.begin(115200);
    pinMode(LED_BUILTIN, OUTPUT);

    LionTask::Setup();

#if __has_include(<functional>)
    // Run a lambda periodically without writing a subclass (ESP only). The task
    // is created on the heap and lives for the program's lifetime (repeat = true).
    LionSimpleTask::ExecuteEachMs([]() {
        Serial.println(F("stat — lambda task tick (ESP only)"));
    }, 3000, F("Stat"));
#endif
}

void loop()
{
    // Pump the scheduler as often as possible. One regular task runs per call
    // (round-robin); critical tasks all run every call.
    LionTask::Loop();
}
