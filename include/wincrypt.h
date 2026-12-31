#ifndef CPRIME_WINCRYPT_H
#define CPRIME_WINCRYPT_H

#include <windows.h>

typedef unsigned long long HCRYPTPROV;
typedef unsigned long long HCRYPTPROV_LEGACY;
typedef void *HCERTSTORE;
typedef unsigned int ALG_ID;

typedef struct _CRYPT_INTEGER_BLOB {
  DWORD cbData;
  BYTE *pbData;
} CRYPT_INTEGER_BLOB, *PCRYPT_INTEGER_BLOB;
typedef CRYPT_INTEGER_BLOB CRYPT_OBJID_BLOB;
typedef CRYPT_INTEGER_BLOB CERT_NAME_BLOB;
typedef struct _CRYPT_ALGORITHM_IDENTIFIER {
  LPSTR pszObjId;
  CRYPT_OBJID_BLOB Parameters;
} CRYPT_ALGORITHM_IDENTIFIER, *PCRYPT_ALGORITHM_IDENTIFIER;

typedef struct _CERT_INFO {
  DWORD dwVersion;
  CRYPT_INTEGER_BLOB SerialNumber;
  CRYPT_ALGORITHM_IDENTIFIER SignatureAlgorithm;
  CERT_NAME_BLOB Issuer;
  FILETIME NotBefore;
  FILETIME NotAfter;
} CERT_INFO, *PCERT_INFO;

typedef struct _CERT_CONTEXT {
  DWORD dwCertEncodingType;
  BYTE *pbCertEncoded;
  DWORD cbCertEncoded;
  PCERT_INFO pCertInfo;
  HCERTSTORE hCertStore;
} CERT_CONTEXT, *PCERT_CONTEXT;
typedef const CERT_CONTEXT *PCCERT_CONTEXT;

#define CERT_KEY_PROV_INFO_PROP_ID 2
#define CERT_NAME_SIMPLE_DISPLAY_TYPE 4
#define CERT_STORE_PROV_SYSTEM_A ((LPCSTR)9)
#define CERT_STORE_READONLY_FLAG 0x00008000UL
#define CERT_SYSTEM_STORE_CURRENT_USER (1UL << 16)
#define CERT_SYSTEM_STORE_LOCAL_MACHINE (2UL << 16)

#ifdef __cplusplus
extern "C" {
#endif
BOOL CryptAcquireContextA(HCRYPTPROV*, LPCSTR, LPCSTR, DWORD, DWORD);
BOOL CryptGenRandom(HCRYPTPROV, DWORD, BYTE*);
BOOL CryptReleaseContext(HCRYPTPROV, DWORD);

HCERTSTORE CertOpenStore(LPCSTR provider, DWORD encoding,
                         ULONG_PTR crypt_provider, DWORD flags,
                         const void *params);
BOOL CertCloseStore(HCERTSTORE store, DWORD flags);
PCCERT_CONTEXT CertEnumCertificatesInStore(HCERTSTORE store,
                                            PCCERT_CONTEXT previous);
PCCERT_CONTEXT CertDuplicateCertificateContext(PCCERT_CONTEXT cert);
BOOL CertFreeCertificateContext(PCCERT_CONTEXT cert);
BOOL CertGetCertificateContextProperty(PCCERT_CONTEXT cert, DWORD property,
                                       void *data, DWORD *data_length);
LONG CertVerifyTimeValidity(const FILETIME *verify_time,
                            const CERT_INFO *cert_info);
DWORD CertGetNameStringA(PCCERT_CONTEXT cert, DWORD name_type,
                         DWORD flags, void *type_parameter,
                         LPSTR name, DWORD name_length);

#ifdef __cplusplus
}
#endif
#ifdef UNICODE
#define CryptAcquireContext CryptAcquireContextW
#else
#define CryptAcquireContext CryptAcquireContextA
#endif

#endif
