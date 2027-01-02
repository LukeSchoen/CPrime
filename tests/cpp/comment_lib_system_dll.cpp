#include <windows.h>
#include <wincrypt.h>

#pragma comment(lib, "advapi32")

int main() {
  HCRYPTPROV provider = 0;
  if (!CryptAcquireContextA(&provider, 0, 0, PROV_RSA_FULL,
                            CRYPT_VERIFYCONTEXT))
    return 1;
  return CryptReleaseContext(provider, 0) ? 0 : 2;
}
