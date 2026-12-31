#ifndef CPRIME_SECURITY_H
#define CPRIME_SECURITY_H

#include <windows.h>

typedef long SECURITY_STATUS;

#ifndef __SECHANDLE_DEFINED__
#define __SECHANDLE_DEFINED__
typedef struct _SecHandle {
  ULONG_PTR dwLower;
  ULONG_PTR dwUpper;
} SecHandle, *PSecHandle;
#endif

typedef SecHandle CredHandle;
typedef PSecHandle PCredHandle;
typedef SecHandle CtxtHandle;
typedef PSecHandle PCtxtHandle;

typedef struct _CPRIME_TIME_STAMP {
  DWORD LowPart;
  long HighPart;
} TimeStamp, *PTimeStamp;

typedef struct _SecBuffer {
  unsigned long cbBuffer;
  unsigned long BufferType;
  void *pvBuffer;
} SecBuffer, *PSecBuffer;

typedef struct _SecBufferDesc {
  unsigned long ulVersion;
  unsigned long cBuffers;
  PSecBuffer pBuffers;
} SecBufferDesc, *PSecBufferDesc;

typedef struct _SecPkgContext_StreamSizes {
  unsigned long cbHeader;
  unsigned long cbTrailer;
  unsigned long cbMaximumMessage;
  unsigned long cBuffers;
  unsigned long cbBlockSize;
} SecPkgContext_StreamSizes, *PSecPkgContext_StreamSizes;

#define SECBUFFER_VERSION 0
#define SECBUFFER_EMPTY 0
#define SECBUFFER_DATA 1
#define SECBUFFER_TOKEN 2
#define SECBUFFER_EXTRA 5
#define SECBUFFER_STREAM_TRAILER 6
#define SECBUFFER_STREAM_HEADER 7

#define SECURITY_NATIVE_DREP 0x00000010
#define SECPKG_CRED_INBOUND 0x00000001
#define ASC_REQ_REPLAY_DETECT 0x00000004
#define ASC_REQ_SEQUENCE_DETECT 0x00000008
#define ASC_REQ_CONFIDENTIALITY 0x00000010
#define ASC_REQ_ALLOCATE_MEMORY 0x00000100
#define ASC_REQ_EXTENDED_ERROR 0x00008000
#define ASC_REQ_STREAM 0x00010000
#define SECPKG_ATTR_STREAM_SIZES 4

#define SEC_E_OK ((SECURITY_STATUS)0x00000000L)
#define SEC_I_CONTINUE_NEEDED ((SECURITY_STATUS)0x00090312L)
#define SEC_I_CONTEXT_EXPIRED ((SECURITY_STATUS)0x00090317L)
#define SEC_E_INCOMPLETE_MESSAGE ((SECURITY_STATUS)0x80090318L)

#ifdef __cplusplus
extern "C" {
#endif

SECURITY_STATUS AcquireCredentialsHandleA(
    LPCSTR principal, LPCSTR package, ULONG credential_use,
    LPVOID logon_id, LPVOID auth_data, LPVOID get_key_fn,
    LPVOID get_key_arg, PCredHandle credentials, PTimeStamp expiry);
SECURITY_STATUS FreeCredentialsHandle(PCredHandle credentials);
SECURITY_STATUS AcceptSecurityContext(
    PCredHandle credentials, PCtxtHandle context, PSecBufferDesc input,
    ULONG requirements, ULONG target_data_rep, PCtxtHandle new_context,
    PSecBufferDesc output, ULONG *context_attrs, PTimeStamp expiry);
SECURITY_STATUS DeleteSecurityContext(PCtxtHandle context);
SECURITY_STATUS QueryContextAttributesA(PCtxtHandle context, ULONG attribute,
                                        LPVOID buffer);
SECURITY_STATUS FreeContextBuffer(LPVOID buffer);
SECURITY_STATUS EncryptMessage(PCtxtHandle context, ULONG quality,
                               PSecBufferDesc message, ULONG sequence);
SECURITY_STATUS DecryptMessage(PCtxtHandle context, PSecBufferDesc message,
                               ULONG sequence, ULONG *quality);

#ifdef __cplusplus
}
#endif

#ifndef QueryContextAttributes
#define QueryContextAttributes QueryContextAttributesA
#endif

#endif
