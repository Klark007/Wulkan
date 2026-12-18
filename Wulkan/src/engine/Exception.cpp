#include "Exception.h"

const char* EngineException::what() const noexcept
{
	return format_msg.c_str();
}