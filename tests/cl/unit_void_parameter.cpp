// `(VOID)` with VOID a typedef for void is an empty C parameter list.

typedef void VOID;
#define WINAPI __stdcall

extern "C" int WINAPI no_arguments(VOID);

extern "C" int WINAPI no_arguments(VOID)
{
  return 0;
}

int main()
{
  return ::no_arguments();
}
