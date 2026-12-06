// HTTP server on port 80: the page plus the JSON API.
#pragma once
#include <WebServer.h>

extern WebServer server;

void webBegin(); // register routes and start listening (once the network is up)
void webLoop();  // handleClient()
