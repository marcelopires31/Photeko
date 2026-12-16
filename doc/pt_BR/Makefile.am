# $Id$

SUBDIRS =								\
	images

TARGET_DIR = $(datadir)/doc/photeko/html/pt_BR
STYLESHEET = ../photeko.xsl
DOCUMENT = photeko.xml

# We set GPATH here; this gives us semantics for GNU make
# which are more like other make's VPATH, when it comes to
# whether a source that is a target of one rule is then
# searched for in VPATH/GPATH.
GPATH = $(srcdir)

DOC_STAMPS = html-build.stamp

EXTRA_DIST = $(DOCUMENT)
CLEANFILES = $(DOC_STAMPS)

all-local: html-build.stamp

html-build.stamp: $(srcdir)/$(DOCUMENT) $(srcdir)/$(STYLESHEET)
	@echo "*** Building Brazilian Portuguese documentation ***"
	@-chmod -R u+w $(srcdir)
	@mkdir -p $(srcdir)/html.new
	@if $(XSLTPROC) --nonet -o $(srcdir)/html.new/ $(srcdir)/$(STYLESHEET) $(srcdir)/$(DOCUMENT) 2>/dev/null; then \
		rm -rf $(srcdir)/html; mv $(srcdir)/html.new $(srcdir)/html; \
	else \
		echo "*** docbook-xsl not available: keeping pre-built HTML docs ***"; rm -rf $(srcdir)/html.new; \
	fi
	touch html-build.stamp

maintainer-clean-local: clean
	(cd $(srcdir) && rm -rf html)

install-data-local:
	installfiles=`echo $(srcdir)/html/*`;				\
	if test "$$installfiles" = '$(srcdir)/html/*'; then		\
		echo "--- Nothing to install";				\
	else								\
		$(mkinstalldirs) $(DESTDIR)$(TARGET_DIR);		\
		for file in $$installfiles; do				\
			echo "--- Installing "$$file;			\
			$(INSTALL_DATA) $$file $(DESTDIR)$(TARGET_DIR);	\
		done;							\
	fi

uninstall-local:
	rm -rf $(DESTDIR)$(TARGET_DIR)/*

dist-check-xsltproc: all

dist-hook: dist-check-xsltproc dist-hook-local
	mkdir $(distdir)/html
	-cp $(srcdir)/html/* $(distdir)/html

.PHONY: dist-hook-local

# vi:set ts=8 sw=8 noet ai nocindent syntax=automake:
