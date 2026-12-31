#ifndef CPRIME_WS2TCPIP_H
#define CPRIME_WS2TCPIP_H

#include <winsock2.h>

#ifndef AI_PASSIVE
#define AI_PASSIVE 0x00000001
#endif

typedef struct addrinfo {
  int ai_flags;
  int ai_family;
  int ai_socktype;
  int ai_protocol;
  unsigned long long ai_addrlen;
  char *ai_canonname;
  struct sockaddr *ai_addr;
  struct addrinfo *ai_next;
} ADDRINFOA, *PADDRINFOA;

typedef ADDRINFOA addrinfo;

#ifdef __cplusplus
extern "C" {
#endif

int getaddrinfo(const char *node, const char *service,
                const struct addrinfo *hints, struct addrinfo **result);
void freeaddrinfo(struct addrinfo *result);

#ifdef __cplusplus
}
#endif

#endif
