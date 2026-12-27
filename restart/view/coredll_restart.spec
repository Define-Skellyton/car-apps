# coredll functions this app needs on top of SPAppstore's lists.
@dll COREDLL.dll
DWORD SetSystemPowerState(LPCWSTR state, DWORD flags, DWORD options);
