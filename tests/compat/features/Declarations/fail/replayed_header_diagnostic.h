#pragma once
/* A member body saved from this header and replayed for the instantiation
   below.  The name it uses is undeclared, so the diagnostic must name this
   file and the line here - not the caller file with this line number. */
template<class T>
struct ReplayedBody
{
  T value;
  int broken()
  {
    return replayed_header_missing_name + value;
  }
};
