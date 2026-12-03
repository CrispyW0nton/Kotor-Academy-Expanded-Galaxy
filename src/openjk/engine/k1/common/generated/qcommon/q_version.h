/* #undef SOURCE_DATE */
#define GIT_TAG "latest"
/* #undef BUILD_PORTABLE */

#if !defined(SOURCE_DATE)
#  define SOURCE_DATE __DATE__
#endif
