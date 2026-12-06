// In-memory stand-in for src/show/store.cpp (NVS) so the sim can exercise
// save / reset / last-used.
namespace show {
static std::string g_stored[SCRIPT_COUNT];
static bool g_has[SCRIPT_COUNT];
static uint8_t g_lastId = 0;
static int g_storeWrites = 0;

bool storeLoad(uint8_t id, char *buf, size_t cap) {
  if (id >= SCRIPT_COUNT || !g_has[id] || g_stored[id].size() + 1 > cap) return false;
  memcpy(buf, g_stored[id].c_str(), g_stored[id].size() + 1);
  return true;
}
bool storeSave(uint8_t id, const char *json) {
  if (id >= SCRIPT_COUNT) return false;
  g_stored[id] = json;
  g_has[id] = true;
  g_storeWrites++;
  return true;
}
void storeErase(uint8_t id) {
  if (id < SCRIPT_COUNT) g_has[id] = false;
}
uint8_t storeLoadLast() {
  return g_lastId;
}
void storeSaveLast(uint8_t id) {
  g_lastId = id;
}
} // namespace show
