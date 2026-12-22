// Leaks are not reported. Apple's compiler cannot find them, so the result of a test run would
// depend on the computer.
extern "C" const char* __asan_default_options()
{
	return "detect_leaks=0";
}
