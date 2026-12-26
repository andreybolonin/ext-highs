PHP_ARG_ENABLE([highs], [whether to enable HiGHS],
  [AS_HELP_STRING([--enable-highs], [Enable HiGHS allocation support])], [yes])

if test "$PHP_HIGHS" != "no"; then
  PKG_CHECK_MODULES([HIGHS], [highs >= 1.10])
  AS_IF([$PKG_CONFIG --atleast-version=1.16.0 highs], [
    AC_DEFINE([HAVE_HIGHS_THREAD_SCHEDULER], [1], [HiGHS has the thread scheduler API])
  ])
  PHP_EVAL_INCLINE([$HIGHS_CFLAGS])
  PHP_EVAL_LIBLINE([$HIGHS_LIBS], [HIGHS_SHARED_LIBADD])
  PHP_SUBST([HIGHS_SHARED_LIBADD])
  PHP_NEW_EXTENSION([highs], [highs.c], [$ext_shared])
fi
