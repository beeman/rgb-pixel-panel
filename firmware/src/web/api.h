// JSON API: /api/state, /api/modes, /api/set, /api/frame, /api/show.
#pragma once
#include <Arduino.h>

String stateJson();
String modesJson();
void sendJson(int code, const String &body);
String showJson();
void handleShowPost();
void handleSet();
void handleFrame(); // GET /api/frame (live preview)
