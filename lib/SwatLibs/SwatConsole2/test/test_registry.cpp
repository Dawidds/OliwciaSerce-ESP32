// SwatConsole2 — test_registry.cpp
// Native unit tests for CRegistry + CSymbol.
// Run with: pio test -e native    (from SwatConsole2/test/ directory)

#include <unity.h>
#include "CRegistry.h"

// ── Test variables (simulate user's global vars) ─────────────────────────

static int32_t testInt   = 42;
static float   testFloat = 3.14f;
static bool    testBool  = true;

// ── Tests ────────────────────────────────────────────────────────────────

void test_add_and_find_var() {
  CRegistry reg;
  bool ok = reg.addVar("plot.pos.x", CVarType::I32, &testInt, "X position");
  TEST_ASSERT_TRUE(ok);
  TEST_ASSERT_EQUAL(1, reg.count());

  CSymbol* sym = reg.findByName("plot.pos.x");
  TEST_ASSERT_NOT_NULL(sym);
  TEST_ASSERT_EQUAL_STRING("plot.pos.x", sym->name);
  TEST_ASSERT_EQUAL_STRING("X position", sym->desc);
  TEST_ASSERT_EQUAL(CVarType::I32, sym->type);
  TEST_ASSERT_EQUAL_PTR(&testInt, sym->var.ptr);

  // Read actual value through the symbol's pointer
  int32_t readBack = *static_cast<int32_t*>(sym->var.ptr);
  TEST_ASSERT_EQUAL_INT32(42, readBack);
}

void test_find_returns_null_for_missing() {
  CRegistry reg;
  reg.addVar("existing", CVarType::Bool, &testBool);
  TEST_ASSERT_NULL(reg.findByName("nonexistent"));
  TEST_ASSERT_NULL(reg.findByName(nullptr));
}

void test_add_func() {
  CRegistry reg;

  // A simple test handler
  auto handler = [](void* ctx, const char* argv[], uint8_t argc) {
    (void)ctx; (void)argv; (void)argc;
  };

  bool ok = reg.addFunc("plot.redraw", handler, nullptr, "Redraw plot");
  TEST_ASSERT_TRUE(ok);

  CSymbol* sym = reg.findByName("plot.redraw");
  TEST_ASSERT_NOT_NULL(sym);
  TEST_ASSERT_EQUAL(CVarType::Func, sym->type);
  TEST_ASSERT_EQUAL_STRING("Redraw plot", sym->desc);
  TEST_ASSERT_NOT_NULL(sym->func.handler);
}

void test_prefix_search() {
  CRegistry reg;
  reg.addVar("plot.pos.x", CVarType::I32, &testInt);
  reg.addVar("plot.pos.y", CVarType::I32, &testInt);
  reg.addVar("plot.color", CVarType::U8, &testInt);
  reg.addVar("motor.speed", CVarType::Float, &testFloat);

  // "plot." should match 3 entries
  TEST_ASSERT_EQUAL(3, reg.findByPrefix("plot."));

  // "plot.pos" should match 2
  TEST_ASSERT_EQUAL(2, reg.findByPrefix("plot.pos"));

  // "motor" should match 1
  const CSymbol* results[4];
  uint16_t found = reg.findByPrefix("motor", results, 4);
  TEST_ASSERT_EQUAL(1, found);
  TEST_ASSERT_EQUAL_STRING("motor.speed", results[0]->name);

  // Empty prefix matches all
  TEST_ASSERT_EQUAL(4, reg.findByPrefix(""));
}

void test_nvs_key_sets_persistent_flag() {
  CRegistry reg;
  reg.addVar("saved.var", CVarType::I32, &testInt, nullptr, "svK");

  CSymbol* sym = reg.findByName("saved.var");
  TEST_ASSERT_NOT_NULL(sym);
  TEST_ASSERT_TRUE(sym->flags & CS_PERSISTENT);
  TEST_ASSERT_EQUAL_STRING("svK", sym->var.nvsKey);
}

void test_var_without_nvs_not_persistent() {
  CRegistry reg;
  reg.addVar("temp.var", CVarType::I32, &testInt);

  CSymbol* sym = reg.findByName("temp.var");
  TEST_ASSERT_NOT_NULL(sym);
  TEST_ASSERT_FALSE(sym->flags & CS_PERSISTENT);
  TEST_ASSERT_NULL(sym->var.nvsKey);
}

void test_registry_full() {
  // Use a small registry to test overflow
  CRegistry reg;
  char names[SC_MAX_SYMBOLS + 2][16];

  for (int i = 0; i < SC_MAX_SYMBOLS; i++) {
    snprintf(names[i], sizeof(names[i]), "var_%d", i);
    TEST_ASSERT_TRUE(reg.addVar(names[i], CVarType::I32, &testInt));
  }

  // Registry is now full — next add should fail
  TEST_ASSERT_FALSE(reg.addVar("overflow", CVarType::I32, &testInt));
  TEST_ASSERT_EQUAL(SC_MAX_SYMBOLS, reg.count());
}

void test_null_name_rejected() {
  CRegistry reg;
  TEST_ASSERT_FALSE(reg.addVar(nullptr, CVarType::I32, &testInt));
  TEST_ASSERT_FALSE(reg.addFunc(nullptr, [](void*, const char*[], uint8_t){}));
  TEST_ASSERT_EQUAL(0, reg.count());
}

// ── Unity test runner ────────────────────────────────────────────────────

int main() {
  UNITY_BEGIN();

  RUN_TEST(test_add_and_find_var);
  RUN_TEST(test_find_returns_null_for_missing);
  RUN_TEST(test_add_func);
  RUN_TEST(test_prefix_search);
  RUN_TEST(test_nvs_key_sets_persistent_flag);
  RUN_TEST(test_var_without_nvs_not_persistent);
  RUN_TEST(test_registry_full);
  RUN_TEST(test_null_name_rejected);

  return UNITY_END();
}
