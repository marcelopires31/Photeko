dnl Process this file with autoconf to produce a configure script.

AC_INIT([photeko], [1.15.1])
AC_CONFIG_SRCDIR([src/photeko.h])
AM_INIT_AUTOMAKE([foreign subdir-objects])

AC_CONFIG_MACRO_DIRS([m4])

# Enable silent rules if supported
m4_ifdef([AM_SILENT_RULES], [AM_SILENT_RULES([yes])])

AM_MAINTAINER_MODE

AC_PROG_CC

AC_PROG_INSTALL
AC_PROG_LN_S
AC_PROG_INTLTOOL

AC_SEARCH_LIBS([sqrtf], [m], ,AC_MSG_ERROR([Unable to find math library]))

# for plugins
LT_INIT([disable-static])

pkg_modules="gtk4 >= 4.12"
PKG_CHECK_MODULES(PACKAGE, [$pkg_modules])

sox_modules="sox >= 14.2.0"
PKG_CHECK_MODULES(SOX, [$sox_modules])

plugins_modules="cairo >= 1.6 glib-2.0 > 2.18.0"
PKG_CHECK_MODULES(PLUGINS, [$plugins_modules])

# get svn revision
REVISION=""
if test "x${REVISION}" = "xr0"
then
	SVN=`which svn 2>/dev/null`
	if test -d ".svn" -a "x${SVN}" != "x" -a -x "${SVN}"
	then
		REVISION=r`$SVN info|grep 'Last Changed Rev'|cut -d' ' -f4`
	fi
fi
if test "x${REVISION}" != "xr0"
then
	# force debug mode for a SVN working copy
	CFLAGS="-g -Wall"
else
	REVISION="-1"
fi
AC_DEFINE_UNQUOTED(REVISION, "$REVISION", [subversion revision number])

AC_SUBST(PACKAGE_CFLAGS)
AC_SUBST(PACKAGE_LIBS)

AC_SUBST(SOX_CFLAGS)
AC_SUBST(SOX_LIBS)

AC_SUBST(PLUGINS_CFLAGS)
AC_SUBST(PLUGINS_LIBS)

GETTEXT_PACKAGE=photeko
AC_SUBST(GETTEXT_PACKAGE)
AC_DEFINE_UNQUOTED(GETTEXT_PACKAGE,"$GETTEXT_PACKAGE", [Gettext package.])

AC_PATH_PROG([XSLTPROC], [xsltproc], [xsltproc])

AM_CONDITIONAL([ENABLE_XSLTPROC], [test x"$enable_xsltproc" = x"yes"])

dnl Add the languages which your application supports here.
ALL_LINGUAS="`sed -e '/^#/d' $srcdir/po/LINGUAS`"
AM_GLIB_GNU_GETTEXT

GTK_VERSION=`$PKG_CONFIG --modversion gtk4`
SOX_VERSION=`$PKG_CONFIG --modversion sox`

AC_OUTPUT([
Makefile
src/Makefile
transitions/Makefile
doc/Makefile
doc/en/Makefile
doc/en/photeko.xml
doc/en/images/Makefile
doc/fr/Makefile
doc/fr/photeko.xml
doc/fr/images/Makefile
doc/es/Makefile
doc/es/photeko.xml
doc/es/images/Makefile
doc/pt_BR/Makefile
doc/pt_BR/photeko.xml
doc/pt_BR/images/Makefile
po/Makefile.in
icons/Makefile
icons/16x16/Makefile
icons/24x24/Makefile
icons/48x48/Makefile
icons/scalable/Makefile
])

echo ""
echo "Photeko configuration:"
echo "--------------------------"
echo ""
echo "Install in  :       ${prefix}/bin"
echo "GTK version :       ${GTK_VERSION}"
echo "SOX version :       ${SOX_VERSION}"
if test "${REVISION}" != "-1"
then
	echo "SVN revision:       ${REVISION}"
fi
echo ""
