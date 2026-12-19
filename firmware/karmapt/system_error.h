#pragma once
#ifdef ARDUINO
#include <H4DSystemError.h>
#else
#include "../libraries/H4DCommon/src/H4DSystemError.h"
#endif

SystemError current_system_error();
