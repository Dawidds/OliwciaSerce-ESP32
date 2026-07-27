#pragma once
// #include "Config_Defs.h"
// #include "Config_LGFX.hpp"
// #include "Config_Vars.h"
// #include "Macros.h"
#include <Arduino.h>
#include <cstring>
extern LGFX tft;


class GridCanvas {
  struct GridCanvasCell {
    // LGFX Sprite as rendering target
    LGFX_Sprite sprite;
    // Screen position for DMA push
    int16_t screenX = 0;
    int16_t screenY = 0;
  };

  struct GridCanvasCellDirtyMap {
    bool isDirty = false;
  };

  int16_t                  _x, _y;
  int16_t                  _w, _h;
  static constexpr int16_t gridCellSizeX = 16;
  static constexpr int16_t gridCellSizeY = 16;

  // Grid dimensions in cells
  int16_t _gridCellsW, _gridCellsH;

  // Double buffers (PSRAM for sprites)
  GridCanvasCell**         _cells[2];         // 2D array of cells for each buffer
  GridCanvasCellDirtyMap** _dirtyMap[2];     // 2D array of dirty flags for each buffer (DRAM)
  uint8_t                  _currentBuffer;    // Which buffer is active (0 or 1)

public:
  uint16_t bgColor = TFT_BLACK;

  GridCanvas(int16_t x, int16_t y, int16_t w, int16_t h)
      : _x(x), _y(y), _w(w), _h(h), _currentBuffer(0) {
    _gridCellsW = (_w + gridCellSizeX - 1) / gridCellSizeX;
    _gridCellsH = (_h + gridCellSizeY - 1) / gridCellSizeY;
    _cells[0]    = nullptr;
    _cells[1]    = nullptr;
    _dirtyMap[0] = nullptr;
    _dirtyMap[1] = nullptr;
  }

  ~GridCanvas() {
    deinit();
  }

  void init() {
    // Allocate both buffers
    for (int buf = 0; buf < 2; buf++) {
      // Allocate 2D array of cells (PSRAM)
      _cells[buf] = (GridCanvasCell**)malloc(_gridCellsH * sizeof(GridCanvasCell*));
      for (int ty = 0; ty < _gridCellsH; ty++) {
        _cells[buf][ty] = (GridCanvasCell*)malloc(_gridCellsW * sizeof(GridCanvasCell));
        for (int tx = 0; tx < _gridCellsW; tx++) {
          new (&_cells[buf][ty][tx]) GridCanvasCell();
          // Initialize sprite for each cell
          _cells[buf][ty][tx].sprite.setColorDepth(16);
          _cells[buf][ty][tx].sprite.createSprite(gridCellSizeX, gridCellSizeY);
          _cells[buf][ty][tx].sprite.fillScreen(bgColor);
          _cells[buf][ty][tx].screenX = _x + tx * gridCellSizeX;
          _cells[buf][ty][tx].screenY = _y + ty * gridCellSizeY;
        }
      }

      // Allocate dirty map (DRAM)
      _dirtyMap[buf] = (GridCanvasCellDirtyMap**)malloc(_gridCellsH * sizeof(GridCanvasCellDirtyMap*));
      for (int ty = 0; ty < _gridCellsH; ty++) {
        _dirtyMap[buf][ty] = (GridCanvasCellDirtyMap*)malloc(_gridCellsW * sizeof(GridCanvasCellDirtyMap));
        memset(_dirtyMap[buf][ty], 0, _gridCellsW * sizeof(GridCanvasCellDirtyMap));
      }
    }
  }

  void deinit() {
    for (int buf = 0; buf < 2; buf++) {
      if (_cells[buf]) {
        for (int ty = 0; ty < _gridCellsH; ty++) {
          for (int tx = 0; tx < _gridCellsW; tx++) {
            _cells[buf][ty][tx].sprite.deleteSprite();
          }
          free(_cells[buf][ty]);
        }
        free(_cells[buf]);
        _cells[buf] = nullptr;
      }
      if (_dirtyMap[buf]) {
        for (int ty = 0; ty < _gridCellsH; ty++) {
          free(_dirtyMap[buf][ty]);
        }
        free(_dirtyMap[buf]);
        _dirtyMap[buf] = nullptr;
      }
    }
  }

  void clear() {
    uint8_t buf = _currentBuffer;
    for (int ty = 0; ty < _gridCellsH; ty++) {
      for (int tx = 0; tx < _gridCellsW; tx++) {
        _cells[buf][ty][tx].sprite.fillScreen(bgColor);
        _dirtyMap[buf][ty][tx].isDirty = true;
      }
    }
  }

  // Helper: convert canvas coordinates to cell + inside coordinates
  static inline void canvasToCell(int16_t canvasX, int16_t canvasY,
                                   int16_t& cellX, int16_t& cellY,
                                   int16_t& insideX, int16_t& insideY) {
    cellX   = canvasX >> 4;        // Divide by 16
    cellY   = canvasY >> 4;
    insideX = canvasX & 15;        // Modulo 16
    insideY = canvasY & 15;
  }

  void drawPixel(int16_t x, int16_t y, uint16_t color) {
    if (x < 0 || x >= _w || y < 0 || y >= _h) return;

    uint8_t buf = _currentBuffer;
    int16_t cellX, cellY, insideX, insideY;
    canvasToCell(x, y, cellX, cellY, insideX, insideY);

    if (cellX < 0 || cellX >= _gridCellsW || cellY < 0 || cellY >= _gridCellsH) return;

    _cells[buf][cellY][cellX].sprite.drawPixel(insideX, insideY, color);
    _dirtyMap[buf][cellY][cellX].isDirty = true;
  }

  void drawFastVLine(int16_t x, int16_t y1, int16_t h, uint16_t color) {
    if (x < 0 || x >= _w || h <= 0) return;

    int16_t y2 = y1 + h - 1;
    if (y2 < 0 || y1 >= _h) return;

    // Clamp to canvas
    y1 = (y1 < 0) ? 0 : y1;
    y2 = (y2 >= _h) ? _h - 1 : y2;

    uint8_t buf = _currentBuffer;

    // Figure out which cells this line spans
    int16_t cellX, cellY1, cellY2, insideX, insideY1, insideY2;
    canvasToCell(x, y1, cellX, cellY1, insideX, insideY1);
    canvasToCell(x, y2, cellX, cellY2, insideX, insideY2);

    if (cellX < 0 || cellX >= _gridCellsW) return;

    // Line spans multiple cells vertically
    for (int ty = cellY1; ty <= cellY2; ty++) {
      if (ty < 0 || ty >= _gridCellsH) continue;

      // Determine Y range within this cell
      int16_t cellStartY = (ty == cellY1) ? insideY1 : 0;
      int16_t cellEndY   = (ty == cellY2) ? insideY2 : (gridCellSizeY - 1);

      // Draw line segment in sprite
      _cells[buf][ty][cellX].sprite.drawFastVLine(insideX, cellStartY, cellEndY - cellStartY + 1, color);
      _dirtyMap[buf][ty][cellX].isDirty = true;
    }
  }

  void drawFastHLine(int16_t x1, int16_t y, int16_t w, uint16_t color) {
    if (y < 0 || y >= _h || w <= 0) return;

    int16_t x2 = x1 + w - 1;
    if (x2 < 0 || x1 >= _w) return;

    // Clamp to canvas
    x1 = (x1 < 0) ? 0 : x1;
    x2 = (x2 >= _w) ? _w - 1 : x2;

    uint8_t buf = _currentBuffer;

    // Figure out which cells this line spans
    int16_t cellX1, cellY, cellX2, insideX1, insideY, insideX2;
    canvasToCell(x1, y, cellX1, cellY, insideX1, insideY);
    canvasToCell(x2, y, cellX2, cellY, insideX2, insideY);

    if (cellY < 0 || cellY >= _gridCellsH) return;

    // Line spans multiple cells horizontally
    for (int tx = cellX1; tx <= cellX2; tx++) {
      if (tx < 0 || tx >= _gridCellsW) continue;

      // Determine X range within this cell
      int16_t cellStartX = (tx == cellX1) ? insideX1 : 0;
      int16_t cellEndX   = (tx == cellX2) ? insideX2 : (gridCellSizeX - 1);

      // Draw line segment in sprite
      _cells[buf][cellY][tx].sprite.drawFastHLine(cellStartX, insideY, cellEndX - cellStartX + 1, color);
      _dirtyMap[buf][cellY][tx].isDirty = true;
    }
  }

  void flush(bool swapBuffers = true) {
    uint8_t buf = _currentBuffer;

    // Step 1: Send dirty cells to screen via DMA
    for (int ty = 0; ty < _gridCellsH; ty++) {
      for (int tx = 0; tx < _gridCellsW; tx++) {
        if (_dirtyMap[buf][ty][tx].isDirty) {
          // Push sprite to screen
          _cells[buf][ty][tx].sprite.pushSprite(_cells[buf][ty][tx].screenX,
                                                  _cells[buf][ty][tx].screenY);
        }
      }
    }

    if (!swapBuffers) return;

    // Step 2: Copy dirty map to next buffer (inherit scrolled areas)
    uint8_t nextBuf = 1 - buf;
    for (int ty = 0; ty < _gridCellsH; ty++) {
      memcpy(_dirtyMap[nextBuf][ty], _dirtyMap[buf][ty], _gridCellsW * sizeof(GridCanvasCellDirtyMap));
    }

    // Step 3: Clear only dirty cells in next buffer
    for (int ty = 0; ty < _gridCellsH; ty++) {
      for (int tx = 0; tx < _gridCellsW; tx++) {
        if (_dirtyMap[nextBuf][ty][tx].isDirty) {
          _cells[nextBuf][ty][tx].sprite.fillScreen(bgColor);
          _dirtyMap[nextBuf][ty][tx].isDirty = false;
        }
      }
    }

    // Step 4: Switch buffers
    _currentBuffer = nextBuf;
  }

private:
};