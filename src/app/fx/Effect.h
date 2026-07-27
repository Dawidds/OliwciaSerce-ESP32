#pragma once
#include <Arduino.h>
#include <LedLayer.h>

class Effect {
public:
  virtual ~Effect() {
  }

  virtual void start() {
  }
  virtual void stop() {
  }
  virtual void update(LedLayer& layer) = 0;

  // Registration for effect systen and for Console
  virtual const char* getName() = 0;
  virtual const char* getDescription() {
    return "";
  }
  virtual void registerParameters(Console& console) {};
};
