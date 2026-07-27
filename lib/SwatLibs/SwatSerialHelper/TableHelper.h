#pragma once

#include <Arduino.h>
#include <SerialHelper.h>
#include <functional>
#include <vector>

namespace TableHelper {

enum class Alignment { LEFT,
                       RIGHT,
                       CENTER };

struct Column {
  String header;
  Alignment alignment;
  int minWidth;
  int calculatedWidth;
  bool visible;

  Column(const String &h, Alignment align = Alignment::LEFT, int minW = 0)
      : header(h), alignment(align), minWidth(minW), calculatedWidth(0), visible(true) {
  }
};

class Table;

// Row builder for fluent API
class RowBuilder {
  private:
  Table *table;
  std::vector<String> cells;
  ConsoleColor defaultColor = ConsoleColor::Default;

  public:
  RowBuilder(Table *t) : table(t) {
  }

  // Set default color for the row
  RowBuilder &withColor(ConsoleColor color);

  // Add cell with direct value
  RowBuilder &cell(const String &value);
  RowBuilder &cell(const char *value);
  RowBuilder &cell(int value);
  RowBuilder &cell(unsigned int value);
  RowBuilder &cell(float value);
  RowBuilder &cell(double value);

  // Add cell with lambda (evaluated immediately)
  RowBuilder &cell(std::function<String()> generator);
  RowBuilder &cellColored(ConsoleColor color, std::function<String()> generator);

  // Add cell with printf-style formatting
  RowBuilder &cellf(const char *format, ...);

  // Add cell with ANSI color code (e.g., "\033[31m" for red)
  RowBuilder &cellColored(const String &value, const char *colorCode);
  RowBuilder &cellfColored(const char *colorCode, const char *format, ...);
  RowBuilder &cellfColored(ConsoleColor color, const char *format, ...);

  // Finalize the row (called automatically on destruction or when starting new row)
  void finalize();

  ~RowBuilder() {
    finalize();
  }

  friend class Table;
};

class Table {
  private:
  std::vector<Column> columns;
  std::vector<std::vector<String>> rows;
  String separator = "|";
  bool autoCalculateWidths = true;
  RowBuilder *currentRowBuilder = nullptr;
  int paddingLeft = 1;      // Default 1 space padding
  int paddingRight = 1;     // Default 1 space padding
  bool styleMinimal = true; // minimises separators (uses underlines for horizontal and skips verticals)

  // Helper to calculate display width (handles ANSI codes)
  int getDisplayWidth(const String &str) const;

  // Helper to align text within a width
  String alignText(const String &text, int width, Alignment align) const;

  public:
  Table() = default;
  ~Table();

  // Set padding (spaces between cell content and separator)
  Table &setPadding(int left, int right);
  Table &setPadding(int both); // Set same padding for both sides

  // Start building a new row
  RowBuilder &row();

  // Add column definition
  Table &addColumn(const String &header, Alignment align = Alignment::LEFT, int minWidth = 0);

  // Set column visibility
  Table &setColumnVisible(int colIndex, bool visible);

  // Set separator between columns
  Table &setSeparator(const String &sep);

  // Add a row using variadic template (auto-converts to String)
  template <typename... Args>
  Table &addRow(Args &&...args) {
    std::vector<String> row;
    addToRow(row, std::forward<Args>(args)...);

    if (row.size() != columns.size()) {
      Serial.printf("Warning: Row has %d values but table has %d columns\n", row.size(), columns.size());
    }

    rows.push_back(row);
    return *this;
  }

  // Add row with formatted cell (printf-style)
  Table &addRowFormatted(std::function<void(std::vector<String> &)> formatter);

  // Calculate column widths based on content
  void calculateWidths();

  // Print the table header
  void printHeader() const;

  // Print a separator line
  void printSeparator() const;

  // Print a single row
  void printRow(const std::vector<String> &row) const;

  // Print entire table (header + all rows)
  void print();

  // Clear all rows (keep column definitions)
  void clearRows();

  // Internal: add completed row from RowBuilder
  void addCompletedRow(const std::vector<String> &rowCells);

  // Internal: finalize any pending row
  void finalizePendingRow();

  private:
  friend class RowBuilder;
};

} // namespace TableHelper