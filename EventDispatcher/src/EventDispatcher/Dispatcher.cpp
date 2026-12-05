// Compiles the library's headers inside the library's own project. Most of the library is header-only,
// so without this file the EventDispatcher project only compiles edpch.cpp, and errors in the headers
// would only surface in the projects that include them (UnitTests, SandboxApp).
// Every public header must be reachable from here, either directly or through another header.
#include "edpch.h"
#include "EventDispatcher/Dispatcher.h"
#include "EventDispatcher/Events/KeyEvent.h"
#include "EventDispatcher/Events/MouseEvent.h"
#include "EventDispatcher/Events/WindowEvent.h"
