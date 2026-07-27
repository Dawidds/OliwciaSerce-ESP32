#pragma once
#include <Arduino.h>

// Simple RAII timer: outputs elapsed time after its block end ("}")
class CodeBlockTimer {
  public:
  uint64_t _startTime = 0;
  uint64_t *_output = nullptr;

  CodeBlockTimer(uint64_t *output) : _output(output) {
    _startTime = micros();
  }
  ~CodeBlockTimer() {
    if (_output) {
      *_output = micros() - _startTime;
    }
  }
};

// Resumable timer
// TODO: #defines like CFG_DEBUG_TIMER_WARNINGS to disable warnings potentially stopping inlining
class SimpleTimer {
  public:
  uint64_t _startTime = 0;
  uint64_t _elapsed = 0;
  bool _running = false;

  SimpleTimer(const SimpleTimer &) = delete;            // non-copyable
  SimpleTimer &operator=(const SimpleTimer &) = delete; // non-assignable
  SimpleTimer(SimpleTimer &&) = delete;                 // movable
  SimpleTimer &operator=(SimpleTimer &&) = delete;      // move-assignable

  SimpleTimer(bool startNow = false) {
    _startTime = 0;
    _elapsed = 0;
    _running = false;

    if (startNow) {
      start();
    }
  }

  inline uint64_t reset() {
    uint64_t result = elapsed();
    _elapsed = 0;
    _running = false;
    return result;
  }

  inline uint64_t restart() {
    uint64_t result = reset(); // reset() returns elapsed time
    start();
    return result;
  }

  inline void start() { // also functions as "resume"
    _running = true;
    _startTime = micros();
  }

  inline uint64_t stop() {
    uint64_t curtime = micros(); // take time asap
    // if(!_running) logw("SimpleTimer::stop() called on timer not running");
    if (!_running)
      return _elapsed;

    _running = false;
    _elapsed += curtime - _startTime;
    return _elapsed;
  }

  inline uint64_t elapsed() {
    if (_running) {
      return _elapsed + (micros() - _startTime);
    }
    return _elapsed;
  }
};