include image.mk
BINARIES=fonttotiles getpalette imagetoasm paltoasm paltoppm	\
	pbmtoshr ppmtoscr ppmtoshc ppmtomlt ppmtomc ppmtoshr ppmtosl2	\
	ppmtoslr ppmtorad pptonxi scrtoppm shctoppm shrtopbm	\
	sl2toppm slrtoppm shrtoppm mltoppm mctoppm radtoppm nxitoppm
LIBS=libretroimage libzxnimage
TARGETS=$(LIBS) $(BINARIES)
TASKS=all clean distclean
PREFIX ?= /usr/local
BINDIR ?= $(PREFIX)/bin
LIBDIR ?= $(PREFIX)/lib
MANDIR ?= $(PREFIX)/share/man
EXE ?= $(if $(filter Windows_NT,$(OS)),.exe,)

default: all

.PHONY: $(TASKS) install test

define doit
$(1): $(1)-$(2)
$(1)-$(2):
	+$$(MAKE) -C $(2) $(1)
endef

x := $(foreach task, $(TASKS), $(eval y = $(foreach tgt, $(TARGETS), $(eval $(call doit,$(task),$(tgt))))))

# Parallel builds: build the libraries once before any command that uses them,
# and build libzxnimage only after libretroimage. This stops parallel commands
# from writing the same library archive at the same time.
all-libzxnimage: all-libretroimage
$(BINARIES:%=all-%): | all-libretroimage all-libzxnimage

install: all
	mkdir -p $(DESTDIR)$(BINDIR) $(DESTDIR)$(MANDIR)/man1 $(DESTDIR)$(MANDIR)/man3
	for file in $(BINARIES); do cp $$file/$$file$(EXE) $(DESTDIR)$(BINDIR)/; done
	$(MAKE) -C libretroimage install PREFIX="$(PREFIX)" DESTDIR="$(DESTDIR)" INCLUDEDIR="$(PREFIX)/include" LIBDIR="$(LIBDIR)"
	$(MAKE) -C libzxnimage install PREFIX="$(PREFIX)" DESTDIR="$(DESTDIR)" INCLUDEDIR="$(PREFIX)/include" LIBDIR="$(LIBDIR)"
	cp mansrc/*.1 $(DESTDIR)$(MANDIR)/man1/
	cp mansrc/*.3 $(DESTDIR)$(MANDIR)/man3/

test:
	$(MAKE) -C libretroimage test
	$(MAKE) -C libzxnimage test
