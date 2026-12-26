PHP_ARG_ENABLE([highs], [whether to enable HiGHS],
  [AS_HELP_STRING([--enable-highs], [Enable HiGHS allocation support])], [yes])

if test "$PHP_HIGHS" != "no"; then
  PKG_CHECK_MODULES([HIGHS], [highs >= 1.10])
  PHP_EVAL_INCLINE([$HIGHS_CFLAGS])
  PHP_EVAL_LIBLINE([$HIGHS_LIBS], [HIGHS_SHARED_LIBADD])
  PHP_SUBST([HIGHS_SHARED_LIBADD])
  PHP_NEW_EXTENSION([highs], [highs.c], [$ext_shared])
fi
