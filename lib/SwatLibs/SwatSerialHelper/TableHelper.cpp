#include "TableHelper.h"

#include <Helpers.h>

#include <cstdarg>

namespace TableHelper {

//--ROW BUILDER IMPLEMENTATION---------------------------------------------------------------
RowBuilder &RowBuilder::withColor(ConsoleColor color) {
  defaultColor = color;
  return *this;
}

RowBuilder &RowBuilder::cell(const String &value) {
  if (defaultColor != ConsoleColor::Default) {
    return cellfColored(defaultColor, "%s", value.c_str());
  }
  cells.push_back(value);
  return *this;
}

RowBuilder &RowBuilder::cell(const char *value) {
  if (defaultColor != ConsoleColor::Default) {
    return cellfColored(defaultColor, "%s", value);
  }
  cells.push_back(String(value));
  return *this;
}

RowBuilder &RowBuilder::cell(int value) {
  if (defaultColor != ConsoleColor::Default) {
    return cellfColored(defaultColor, "%d", value);
  }
  cells.push_back(String(value));
  return *this;
}

RowBuilder &RowBuilder::cell(unsigned int value) {
  if (defaultColor != ConsoleColor::Default) {
    return cellfColored(defaultColor, "%u", value);
  }
  cells.push_back(String(value));
  return *this;
}

RowBuilder &RowBuilder::cell(float value) {
  if (defaultColor != ConsoleColor::Default) {
    return cellfColored(defaultColor, "%.2f", value);
  }
  cells.push_back(String(value, 2));
  return *this;
}

RowBuilder &RowBuilder::cell(double value) {
  if (defaultColor != ConsoleColor::Default) {
    return cellfColored(defaultColor, "%.2f", value);
  }
  cells.push_back(String(value, 2));
  return *this;
}

RowBuilder &RowBuilder::cell(std::function<String()> generator) {
  if (defaultColor != ConsoleColor::Default) {
    return cellfColored(defaultColor, "%s", generator().c_str());
  }
  cells.push_back(generator());
  return *this;
}

RowBuilder &RowBuilder::cellColored(ConsoleColor color, std::function<String()> generator) {
  if (color != ConsoleColor::Default)
    cellfColored(color, "%s", generator().c_str());
  else
    cells.push_back(generator());
  return *this;
}

RowBuilder &RowBuilder::cellf(const char *format, ...) {
  char buffer[128];
  va_list args;
  va_start(args, format);
  vsnprintf(buffer, sizeof(buffer), format, args);
  va_end(args);

  if (defaultColor != ConsoleColor::Default) {
    String colored =
        String("\033[") + String((int)defaultColor) + String("m") + String(buffer) + "\033[0m";
    cells.push_back(colored);
  } else {
    cells.push_back(String(buffer));
  }
  return *this;
}

RowBuilder &RowBuilder::cellColored(const String &value, const char *colorCode) {
  String colored = String(colorCode) + value + "\033[0m"; // Add color code and reset
  cells.push_back(colored);
  return *this;
}

RowBuilder &RowBuilder::cellfColored(const char *colorCode, const char *format, ...) {
  char buffer[128];
  va_list args;
  va_start(args, format);
  vsnprintf(buffer, sizeof(buffer), format, args);
  va_end(args);
  String colored = String(colorCode) + String(buffer) + "\033[0m"; // Add color code and reset
  cells.push_back(colored);
  return *this;
}

RowBuilder &RowBuilder::cellfColored(ConsoleColor color, const char *format, ...) {
  char buffer[128];
  va_list args;
  va_start(args, format);
  vsnprintf(buffer, sizeof(buffer), format, args);
  va_end(args);
  if (color != ConsoleColor::Default) {
    String colored =
        String("\033[") + String((int)color) + String("m") + String(buffer) + "\033[0m";
    cells.push_back(colored);
  } else {
    String colored = String(buffer);
    cells.push_back(colored);
  }
  return *this;
}

void RowBuilder::finalize() {
  if (table && !cells.empty()) {
    table->addCompletedRow(cells);
    cells.clear();
  }
}

//--TABLE IMPLEMENTATION---------------------------------------------------------------
Table::~Table() {
  if (currentRowBuilder) {
    delete currentRowBuilder;
    currentRowBuilder = nullptr;
  }
}

RowBuilder &Table::row() {
  // Finalize previous row if exists
  if (currentRowBuilder) {
    currentRowBuilder->finalize();
    delete currentRowBuilder;
  }

  currentRowBuilder = new RowBuilder(this);
  return *currentRowBuilder;
}

void Table::addCompletedRow(const std::vector<String> &rowCells) {
  if (rowCells.size() != columns.size()) {
    Serial.printf("Warning: Row has %d values but table has %d columns\n", rowCells.size(),
                  columns.size());
  }
  rows.push_back(rowCells);
}

void Table::finalizePendingRow() {
  if (currentRowBuilder) {
    currentRowBuilder->finalize();
    delete currentRowBuilder;
    currentRowBuilder = nullptr;
  }
}

Table &Table::setPadding(int left, int right) {
  paddingLeft = left;
  paddingRight = right;
  return *this;
}

Table &Table::setPadding(int both) {
  paddingLeft = both;
  paddingRight = both;
  return *this;
}

int Table::getDisplayWidth(const String &str) const {
  int width = 0;
  bool inEscape = false;

  for (int i = 0; i < str.length(); i++) {
    char c = str[i];

    if (c == '\033') {
      inEscape = true;
    } else if (inEscape) {
      if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) {
        inEscape = false;
      }
    } else {
      width++;
    }
  }

  return width;
}

String Table::alignText(const String &text, int width, Alignment align) const {
  int displayWidth = getDisplayWidth(text);
  int padding = width - displayWidth;

  if (padding <= 0) {
    return text;
  }

  String result;

  switch (align) {
  case Alignment::LEFT:
    result = text;
    for (int i = 0; i < padding; i++) {
      result += ' ';
    }
    break;

  case Alignment::RIGHT:
    for (int i = 0; i < padding; i++) {
      result += ' ';
    }
    result += text;
    break;

  case Alignment::CENTER: {
    int leftPad = padding / 2;
    int rightPad = padding - leftPad;

    for (int i = 0; i < leftPad; i++) {
      result += ' ';
    }
    result += text;
    for (int i = 0; i < rightPad; i++) {
      result += ' ';
    }
    break;
  }
  }

  return result;
}

Table &Table::addColumn(const String &header, Alignment align, int minWidth) {
  columns.push_back(Column(header, align, minWidth));
  return *this;
}

Table &Table::setColumnVisible(int colIndex, bool visible) {
  if (colIndex >= 0 && colIndex < columns.size()) {
    columns[colIndex].visible = visible;
  }
  return *this;
}

Table &Table::setSeparator(const String &sep) {
  separator = sep;
  return *this;
}

Table &Table::addRowFormatted(std::function<void(std::vector<String> &)> formatter) {
  std::vector<String> row;
  row.reserve(columns.size());
  formatter(row);

  if (row.size() != columns.size()) {
    Serial.printf("Warning: Row has %d values but table has %d columns\n", row.size(),
                  columns.size());
  }

  rows.push_back(row);
  return *this;
}

void Table::calculateWidths() {
  // Initialize with header widths and minimum widths
  for (size_t i = 0; i < columns.size(); i++) {
    if (!columns[i].visible) {
      columns[i].calculatedWidth = 0;
      continue;
    }

    int headerWidth = getDisplayWidth(columns[i].header);
    columns[i].calculatedWidth = max(headerWidth, columns[i].minWidth);
  }

  // Check all row values
  for (const auto &row : rows) {
    for (size_t i = 0; i < row.size() && i < columns.size(); i++) {
      if (!columns[i].visible)
        continue;

      int cellWidth = getDisplayWidth(row[i]);
      columns[i].calculatedWidth = max(columns[i].calculatedWidth, cellWidth);
    }
  }
}

void Table::printHeader() const {
  bool first = true;

  // Serial.printf("\033[%dm", static_cast<int>(ConsoleColor::Underline));
  if (styleMinimal) {
    SerialSetColorUnsafe({ConsoleColor::BgWhite, ConsoleColor::Black, ConsoleColor::Bold});
    Serial.print(' ');
  }
  for (const auto &col : columns) {
    if (!col.visible)
      continue;

    if (!first) {
      Serial.print(separator);
    }

    // Add left padding
    for (int i = 0; i < paddingLeft; i++) {
      Serial.print(' ');
    }

    Serial.print(alignText(col.header, col.calculatedWidth, col.alignment));

    // Add right padding
    for (int i = 0; i < paddingRight; i++) {
      Serial.print(' ');
    }

    first = false;
  }
  if (styleMinimal) {
    Serial.print(' ');
    SerialResetColorUnsafe();
  }
  Serial.println();
}

void Table::printSeparator() const {
  bool first = true;

  for (const auto &col : columns) {
    if (!col.visible)
      continue;

    if (!first) {
      // Print '=' for each character in the separator string
      for (int i = 0; i < separator.length(); i++) {
        Serial.print('=');
      }
    }

    // Add padding and separators
    for (int i = 0; i < paddingLeft; i++) {
      Serial.print('=');
    }

    for (int i = 0; i < col.calculatedWidth; i++) {
      Serial.print('=');
    }

    for (int i = 0; i < paddingRight; i++) {
      Serial.print('=');
    }

    first = false;
  }
  Serial.println();
}

void Table::printRow(const std::vector<String> &row) const {
  bool first = true;

  if (styleMinimal) {
    SerialSetColorUnsafe(ConsoleColor::BrightBlack);
    Serial.print('|');
    SerialResetColorUnsafe();
  }

  for (size_t i = 0; i < columns.size(); i++) {
    if (!columns[i].visible)
      continue;

    if (!first) {
      SerialSetColorUnsafe(ConsoleColor::BrightBlack);
      Serial.print(separator);
      SerialResetColorUnsafe();
    }

    // Add left padding
    for (int j = 0; j < paddingLeft; j++) {
      Serial.print(' ');
    }

    String cellValue = (i < row.size()) ? row[i] : "";
    Serial.print(alignText(cellValue, columns[i].calculatedWidth, columns[i].alignment));

    // Add right padding
    for (int j = 0; j < paddingRight; j++) {
      Serial.print(' ');
    }

    first = false;
  }
  if (styleMinimal) {
    SerialSetColorUnsafe(ConsoleColor::BrightBlack);
    Serial.print('|');
    SerialResetColorUnsafe();
  }
  Serial.println();
}

void Table::print() {
  if (styleMinimal) {
    // separator = "";
    // paddingLeft = 1;
    // paddingRight = 1;
  }

  // IMPORTANT: Finalize any pending row before printing
  finalizePendingRow();

  if (autoCalculateWidths) {
    calculateWidths();
  }

  if (!styleMinimal) printSeparator();
  printHeader();
  if (!styleMinimal) printSeparator();

  for (int i = 0; i < rows.size(); i++) {
    if (styleMinimal && i == rows.size() - 1) {
      // Print bottom border for minimal style
      SerialSetColorUnsafe(ConsoleColor::Underline);
    }
    printRow(rows[i]);
    if (styleMinimal && i == rows.size() - 1) {
      SerialResetColorUnsafe();
    }
  }
  if (!styleMinimal) printSeparator();
}

void Table::clearRows() {
  rows.clear();
}

} // namespace TableHelper
