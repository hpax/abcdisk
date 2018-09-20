extern const char platform[];

#ifdef __WIN32__
const char platform[] = "Windows";
#elif defined(__unix__)
const char platform[] = "Unix";
#else
const char platform[] = "Other";
#endif
