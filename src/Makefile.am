## Process this file with automake to produce Makefile.in

AM_CPPFLAGS = \
	$(DEVELOPMENT_CFLAGS) \
	-DPACKAGE_LIB_DIR=\""$(libdir)"\" \
	-DPACKAGE_DATA_DIR=\""$(datadir)"\" \
	-DPACKAGE_LOCALE_DIR=\""$(prefix)/$(DATADIRNAME)/locale"\" \
	@PACKAGE_CFLAGS@ \
	@SOX_CFLAGS@

bin_PROGRAMS = photeko

photeko_SOURCES = \
	imgcellrendereranim.c imgcellrendereranim.h \
	photeko.c photeko.h \
	gtk4-compat.c gtk4-compat.h \
	transition-picker.c transition-picker.h \
	support.c support.h \
	festive.c festive.h \
	undo.c undo.h \
	template.c template.h \
	blur.c blur.h \
	video.c video.h \
	media.c media.h \
	effectpacks.c effectpacks.h \
	canvas.c canvas.h \
	logos.c logos.h \
	timeline.c timeline.h \
	musicmix.c musicmix.h \
	motion.c motion.h \
	brand.c brand.h \
	snapshot.c snapshot.h \
	welcome.c welcome.h \
	category.c category.h \
	main-window.c main-window.h \
	callbacks.c callbacks.h \
	new_slideshow.c new_slideshow.h \
	slideshow_project.c slideshow_project.h \
	audio.c audio.h \
	export.c export.h \
	subtitles.c subtitles.h \
	imgcellrendererpixbuf.c imgcellrendererpixbuf.h \
	img_sox.c img_sox.h \
	video_formats.c video_formats.h

photeko_CFLAGS = \
	-DDATADIR=\"$(datadir)\"

photeko_LDADD = @PACKAGE_LIBS@ @SOX_LIBS@ $(INTLLIBS) -lgmodule-2.0 -lm

# Automatic background blur (see blur.c)
dist_pkgdata_SCRIPTS = photeko-blur.py
dist_bin_SCRIPTS = photeko-setup-blur
