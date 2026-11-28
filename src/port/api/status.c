#include "port/status.h"

const char *status_str(status_t status)
{
    switch (status) {
    case STATUS_OK:            return "OK";
    case STATUS_ERROR:         return "ERROR";
    case STATUS_INVALID_ARG:   return "INVALID_ARG";
    case STATUS_TIMEOUT:       return "TIMEOUT";
    case STATUS_BUSY:          return "BUSY";
    case STATUS_NOT_READY:     return "NOT_READY";
    case STATUS_NOT_SUPPORTED: return "NOT_SUPPORTED";
    case STATUS_NO_MEMORY:     return "NO_MEMORY";
    default:                   return "?";
    }
}
