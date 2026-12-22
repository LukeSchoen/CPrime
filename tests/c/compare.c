// Signed comparisons, and the condition they feed.  A comparison's result is a
// bool in a register, so a negative left operand must not leave its high bits
// behind: `-5 > 0` has to be false, and `-5 < 0` true.
int main() {
  int neg = -5;
  int pos = 3;
  int zero = 0;
  int score = 0;

  if (neg > 0) score += 1;
  if (neg < 0) score += 2;
  if (neg >= 0) score += 4;
  if (neg <= 0) score += 8;
  if (neg == pos) score += 16;
  if (neg != pos) score += 32;
  if (zero > neg) score += 64;
  if (neg > zero) score += 128;

  int m = neg < pos ? neg : pos;
  int n = neg > pos ? neg : pos;
  while (neg < 0) neg += 2;

  return score + m + n + neg;
}
