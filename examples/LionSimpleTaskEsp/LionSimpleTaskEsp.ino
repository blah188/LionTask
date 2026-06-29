// LionTask — LionSimpleTask example (ESP8266 / ESP)
//
// LionSimpleTask runs a lambda on the cooperative scheduler without writing a
// subclass. It needs std::function (<functional>), which ships on ESP but not
// on classic AVR — so this whole sketch is ESP-only and is compiled out (to a
// harmless stub) elsewhere.
//
// Shows both shapes:
//   * ExecuteEachMs(...) — periodic, runs forever.
//   * Execute(...)       — one-shot after a delay, then the task self-deletes.

#include <LionTask.h>

#if __has_include(<functional>)

void setup()
{
    Serial.begin(115200);
    LionTask::Setup();

    // Periodic: print the free heap every 2 s, forever.
    LionSimpleTask::ExecuteEachMs([]() {
        Serial.print(F("free heap: "));
        Serial.println(ESP.getFreeHeap());
    }, 2000, F("Heap"));

    // One-shot: fires once, 5 s after boot, then frees itself.
    LionSimpleTask::Execute([]() {
        Serial.println(F("5 seconds elapsed — one-shot task done"));
    }, 5000, F("Once"));

    // A captured counter: lambdas may capture by value. Here a periodic task
    // owns its own state across invocations.
    static uint32_t ticks = 0;
    LionSimpleTask::ExecuteEachMs([]() {
        Serial.print(F("tick #"));
        Serial.println(++ticks);
    }, 1000, F("Tick"));
}

void loop()
{
    // Pump the scheduler. One regular task runs per call (round-robin).
    LionTask::Loop();
}

#else // no <functional> (e.g. classic AVR): LionSimpleTask is unavailable

void setup()
{
    Serial.begin(115200);
    Serial.println(F("LionSimpleTask needs <functional> (ESP) — not available here."));
}

void loop() {}

#endif
