#pragma once
/* Kernel error codes: negative return values (numbers as in POSIX). */
#define E_NOENT    (-2)
#define E_IO       (-5)
#define E_NOMEM    (-12)
#define E_EXIST    (-17)
#define E_BUSY     (-16)     /* in use */
#define E_NODEV    (-19)
#define E_XDEV     (-18)     /* another volume */
#define E_NOTDIR   (-20)
#define E_ISDIR    (-21)
#define E_INVAL    (-22)
#define E_NOSPC    (-28)
#define E_RDONLY   (-30)
#define E_PIPE     (-32)     /* USB: endpoint stalled */
#define E_RANGE    (-34)
#define E_AGAIN    (-11)     /* not yet: try again */
#define E_NOTCONN  (-107)    /* network: not connected */
#define E_CONNREFUSED (-111) /* network: refused (reset) */
#define E_CONNRESET (-104)   /* network: reset by the other end */
#define E_HOSTUNREACH (-113) /* network: no route, or no answer */
#define E_NETDOWN  (-100)    /* network: no interface or no address */
#define E_NOTEMPTY (-39)
#define E_BADFS    (-74)
#define E_TIMEOUT  (-110)
#define E_NOMEDIUM (-123)
#define E_CANCELED (-125)     /* stopped by the user */
