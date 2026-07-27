#pragma once
#include <Arduino.h>


class UndisposableMemoryArena {
public:
  // Reserve memory
  bool init(size_t size, bool usePsram = false, size_t alignItems = 4) {
    if (usePsram) {
      buffer = heap_caps_malloc(size, MALLOC_CAP_SPIRAM);
    }
    else {
      buffer = heap_caps_malloc(size, MALLOC_CAP_INTERNAL);
    }

    if (!buffer) {
      return false;
    }

    this->bufferSize = size;
    this->align      = alignItems;
    return true;
  }

  size_t getSize() {
    return bufferSize;
  }
  size_t getSizeFree() {
    return bufferSize - offset;
  }
  size_t getSizeUsed() {
    return offset;
  }
  void* getBuffer() {
    return buffer;
  }

  void* malloc(size_t size) {
    if (bufferSize == 0) { // uninitialised
      return nullptr;
    }

    size_t sizeAligned = getSizeAligned(size);
    if (offset + sizeAligned > bufferSize) {
      return nullptr;
    }

    void* ptr = (void*)(buffer + offset);
    offset += sizeAligned;
    return ptr;
  }

  // Frees entire buffer
  void reset() {
    free(buffer);
    buffer     = nullptr;
    offset     = 0;
    bufferSize = 0; // uninitialise
  }

  // Copies object to memory and gives a pointer
  template <typename T> T* copyObject(const T& obj) {
    if (bufferSize == 0) { // uninitialised
      return nullptr;
    }

    size_t sizeAligned = getSizeAligned(sizeof(T));
    if (offset + sizeAligned > bufferSize) {
      return nullptr;
    }

    void* ptr = (void*)(buffer + offset);
    memcpy(ptr, &obj, sizeof(T));
    offset += sizeAligned;
    return ptr;
  }


private:
  void*  buffer     = nullptr;
  size_t bufferSize = 0; // if 0 -> uninitialised
  size_t offset     = 0;
  size_t align      = 4;

  size_t getSizeAligned(size_t size) {
    return (size + (align - 1)) & ~(align - 1);
  }
};