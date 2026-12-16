## Process this file with automake to produce Makefile.in

SUBDIRS = icons src transitions po doc

EXTRA_DIST = \
	README.md \
	MANUAL.pt_BR.md \
	MANUAL.en.md \
	tools/make-help.py \
	autogen.sh \
	photeko.desktop.in \
	intltool-extract.in \
	intltool-merge.in \
	intltool-update.in

dist_doc_DATA = README.md MANUAL.pt_BR.md MANUAL.en.md

ACLOCAL_AMFLAGS = -I m4

uninstall-local:
	rm -rf $(DESTDIR)$(pkgdatadir);

install-data-local:
	@$(NORMAL_INSTALL)
	if test -d $(srcdir)/pixmaps; then \
	  $(mkinstalldirs) $(DESTDIR)$(pkgdatadir)/pixmaps; \
	  for pixmap in $(srcdir)/pixmaps/*; do \
	    if test -f $$pixmap; then \
	      $(INSTALL_DATA) $$pixmap $(DESTDIR)$(pkgdatadir)/pixmaps; \
	    fi \
	  done \
	fi

dist-hook:
	if test -d pixmaps; then \
	  mkdir $(distdir)/pixmaps; \
	  for pixmap in pixmaps/*; do \
	    if test -f $$pixmap; then \
	      cp -p $$pixmap $(distdir)/pixmaps; \
	    fi \
	  done \
	fi

desktopdir = $(datadir)/applications
desktop_in_files = photeko.desktop.in
desktop_DATA = $(desktop_in_files:.desktop.in=.desktop)
@INTLTOOL_DESKTOP_RULE@

mimedir = $(datadir)/mime/packages
dist_mime_DATA = photeko-mime.xml

install-data-hook:
	-update-mime-database $(DESTDIR)$(datadir)/mime 2>/dev/null || true

DISTCLEANFILES = \
	intltool-extract \
	intltool-merge \
	intltool-update \
	$(desktop_DATA)

installcheck-local: tests/run_tests.sh $(wildcard tests/*.py)
	PHOTEKO=$(bindir)/photeko tests/run_tests.sh
