// EXPECT_COMPILE_FAIL: 1
// EXPECT_COMPILE_ERROR: unknown type name 'clImage'
/* The Same Missing Type In A Later Parameter Of The List: The Probe Walks
   Every Parameter Start, Not Just The First, So Each One Has To Keep The
   Declaration Reading And Name The Type It Is Missing. */
void retry(int level, clImage texture);
