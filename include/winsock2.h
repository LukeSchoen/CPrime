// CPrime's minimal WinSock 2 bridge.  It provides the Windows x64 ABI shapes
// used by the native OT editor services without claiming the full SDK surface.
#ifndef CPRIME_WINSOCK2_H
#define CPRIME_WINSOCK2_H

#include <windows.h>

#ifndef _WINSOCK2API_
#define _WINSOCK2API_
#endif
#ifndef _WINSOCKAPI_
#define _WINSOCKAPI_
#endif

typedef unsigned char u_char;
typedef unsigned short u_short;
typedef unsigned int u_int;
typedef unsigned long u_long;
typedef unsigned long long SOCKET;
typedef SOCKET *PSOCKET;

#define INVALID_SOCKET ((SOCKET)(~0ULL))
#define SOCKET_ERROR (-1)

#define WSADESCRIPTION_LEN 256
#define WSASYS_STATUS_LEN 128
typedef struct WSADATA {
  WORD wVersion;
  WORD wHighVersion;
  unsigned short iMaxSockets;
  unsigned short iMaxUdpDg;
  char *lpVendorInfo;
  char szDescription[WSADESCRIPTION_LEN + 1];
  char szSystemStatus[WSASYS_STATUS_LEN + 1];
} WSADATA, *LPWSADATA;

#ifndef AF_UNSPEC
#define AF_UNSPEC 0
#define AF_INET 2
#define AF_INET6 23
#define INADDR_LOOPBACK 0x7f000001UL
#define INADDR_ANY 0x00000000UL
#define INADDR_NONE 0xffffffffUL
#endif

#ifndef SOCK_STREAM
#define SOCK_STREAM 1
#define SOCK_DGRAM 2
#endif

#ifndef SOMAXCONN
#define SOMAXCONN 0x7fffffff
#endif

#ifndef IPPROTO_TCP
#define IPPROTO_TCP 6
#endif

#ifndef SOL_SOCKET
#define SOL_SOCKET 0xffff
#define SO_REUSEADDR 0x0004
#define SO_BROADCAST 0x0020
#define SO_EXCLUSIVEADDRUSE ((int)(~SO_REUSEADDR))
#define SO_SNDBUF 0x1001
#define SO_RCVBUF 0x1002
#define SO_SNDTIMEO 0x1005
#define SO_RCVTIMEO 0x1006
#define SO_ERROR 0x1007
#endif

#ifndef TCP_NODELAY
#define TCP_NODELAY 0x0001
#endif

#ifndef SD_RECEIVE
#define SD_RECEIVE 0
#define SD_SEND 1
#define SD_BOTH 2
#endif

#ifndef WSAEWOULDBLOCK
#define WSAEINTR 10004
#define WSAEWOULDBLOCK 10035
#define WSAEINPROGRESS 10036
#endif

#ifndef FIONBIO
#define FIONBIO 0x8004667e
#endif

#ifndef MSG_PEEK
#define MSG_PEEK 0x2
#endif

#ifndef INADDR_ANY
#define INADDR_ANY ((u_long)0x00000000)
#define INADDR_NONE ((u_long)0xffffffff)
#endif

struct sockaddr {
  u_short sa_family;
  char sa_data[14];
};

struct in_addr {
  u_long s_addr;
};

struct sockaddr_in {
  u_short sin_family;
  u_short sin_port;
  struct in_addr sin_addr;
  char sin_zero[8];
};

typedef struct sockaddr_storage {
  u_short ss_family;
  char __ss_pad[126];
} sockaddr_storage;

#ifndef FD_SETSIZE
#define FD_SETSIZE 64
#endif

typedef struct fd_set {
  u_int fd_count;
  SOCKET fd_array[FD_SETSIZE];
} fd_set;

#define FD_ZERO(set) ((set)->fd_count = 0)
#define FD_SET(s, set) do { \
  SOCKET __fd = (SOCKET)(s); \
  u_int __i; \
  for (__i = 0; __i < (set)->fd_count; __i++) \
    if ((set)->fd_array[__i] == __fd) break; \
  if (__i == (set)->fd_count && (set)->fd_count < FD_SETSIZE) \
    (set)->fd_array[(set)->fd_count++] = __fd; \
} while (0)
#define FD_CLR(s, set) do { \
  SOCKET __fd = (SOCKET)(s); \
  u_int __i; \
  for (__i = 0; __i < (set)->fd_count; __i++) { \
    if ((set)->fd_array[__i] == __fd) { \
      (set)->fd_array[__i] = (set)->fd_array[--(set)->fd_count]; \
      break; \
    } \
  } \
} while (0)
#define FD_ISSET(s, set) __cprime_ws_fd_isset((SOCKET)(s), (set))

struct timeval {
  long tv_sec;
  long tv_usec;
};

#define MAKEWORD(low, high) \
  ((WORD)(((BYTE)((low) & 0xff)) | ((WORD)((BYTE)((high) & 0xff))) << 8))

#ifdef __cplusplus
extern "C" {
#endif

int WSAStartup(WORD version, WSADATA *data);
int WSACleanup(void);
int WSAGetLastError(void);

SOCKET socket(int family, int type, int protocol);
int bind(SOCKET s, const struct sockaddr *name, int namelen);
int listen(SOCKET s, int backlog);
SOCKET accept(SOCKET s, struct sockaddr *addr, int *addrlen);
int connect(SOCKET s, const struct sockaddr *name, int namelen);
int shutdown(SOCKET s, int how);
int closesocket(SOCKET s);
int send(SOCKET s, const char *buffer, int length, int flags);
int recv(SOCKET s, char *buffer, int length, int flags);
int setsockopt(SOCKET s, int level, int option, const char *value, int length);
int getsockopt(SOCKET s, int level, int option, char *value, int *length);
int ioctlsocket(SOCKET s, long command, u_long *argument);
int select(int count, fd_set *readfds, fd_set *writefds,
           fd_set *exceptfds, struct timeval *timeout);
int getpeername(SOCKET s, struct sockaddr *addr, int *addrlen);
int getsockname(SOCKET s, struct sockaddr *addr, int *addrlen);
unsigned long inet_addr(const char *address);
char *inet_ntoa(struct in_addr address);
u_short htons(u_short value);
u_short ntohs(u_short value);
u_long htonl(u_long value);
u_long ntohl(u_long value);

#ifdef __cplusplus
}
#endif

static int __cprime_ws_fd_isset(SOCKET fd, const fd_set *set) {
  u_int i;
  if (!set) return 0;
  for (i = 0; i < set->fd_count; i++)
    if (set->fd_array[i] == fd) return 1;
  return 0;
}

#endif
