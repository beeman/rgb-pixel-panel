#include "server.h"
#include "api.h"
#include "page_html.h"

WebServer server(80);
static bool started = false;

static void handleRoot() {
  server.sendHeader("Cache-Control", "no-store");
  server.send_P(200, "text/html", INDEX_HTML);
}

void webBegin() {
  if (started) return;
  server.on("/", HTTP_GET, handleRoot);
  server.on("/api/state", HTTP_GET, []() { sendJson(200, stateJson()); });
  server.on("/api/modes", HTTP_GET, []() { sendJson(200, modesJson()); });
  server.on("/api/set", handleSet); // GET or POST
  server.on("/api/frame", HTTP_GET, handleFrame);
  server.on("/api/show", HTTP_GET, []() { sendJson(200, showJson()); });
  server.on("/api/show", HTTP_POST, handleShowPost);
  server.onNotFound([]() { server.send(404, "text/plain", "Not found"); });
  server.begin();
  started = true;
}

void webLoop() {
  server.handleClient();
}
