/* Common status codes shared by every layer. */
#ifndef PORT_STATUS_H
#define PORT_STATUS_H

typedef enum {
    STATUS_OK = 0,
    STATUS_ERROR,          /* unspecified failure */
    STATUS_INVALID_ARG,
    STATUS_TIMEOUT,
    STATUS_BUSY,
    STATUS_NOT_READY,      /* used before init, or device not started */
    STATUS_NOT_SUPPORTED,  /* device absent on this board, or feature not available */
    STATUS_NO_MEMORY,
} status_t;

const char *status_str(status_t status);

#endif /* PORT_STATUS_H */
