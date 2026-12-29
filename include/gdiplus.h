#ifndef CPRIME_GDIPLUS_H
#define CPRIME_GDIPLUS_H

namespace Gdiplus {
struct GdiplusStartupInput {
  unsigned int GdiplusVersion;
  void* DebugEventCallback;
  int SuppressBackgroundThread;
  int SuppressExternalCodecs;
  GdiplusStartupInput() : GdiplusVersion(1), DebugEventCallback(0),
                          SuppressBackgroundThread(0),
                          SuppressExternalCodecs(0) {}
};
}

#endif
