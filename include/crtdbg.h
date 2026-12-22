#ifndef PMINI_CRTDBG_H
#define PMINI_CRTDBG_H

typedef struct _CrtMemState {
  void* pBlockHeader;
  unsigned long long lCounts[5];
  unsigned long long lSizes[5];
  unsigned long long lHighWaterCount;
  unsigned long long lTotalCount;
} _CrtMemState;

#endif
