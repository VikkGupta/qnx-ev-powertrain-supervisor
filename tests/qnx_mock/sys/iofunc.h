#ifndef EVPS_HOST_TEST_QNX_IOFUNC_H
#define EVPS_HOST_TEST_QNX_IOFUNC_H
/* Host-test shim only: evps_messages.h uses _IO_MAX to allocate application
 * message IDs. This value is not used to compile or run a QNX target binary. */
#define _IO_MAX 1023u
#endif
