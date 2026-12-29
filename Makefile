include image.mk
BINARIES=fonttotiles getpalette imagetoasm paltoasm paltoppm	\
	pbmtoshr ppmtoscr ppmtoshc ppmtomlt ppmtomc ppmtoshr ppmtosl2	\
	ppmtoslr ppmtorad pptonxi scrtoppm shctoppm shrtopbm	\
	sl2toppm slrtoppm shrtoppm mltoppm mctoppm radtoppm nxitoppm
LIBS=libretroimage libzxnimage
TARGETS=$(LIBS) $(BINARIES)
TASKS=all clean distclean
PREFIX=$(CURDIR)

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

ifeq ($(OS),Windows_NT)
else
install : all
	mkdir -p $(PREFIX)/bin
	for file in $(BINARIES); do cp $$file/$$file $(PREFIX)/bin; done
	$(MAKE) -C libretroimage install PREFIX="$(PREFIX)"
	$(MAKE) -C libzxnimage install PREFIX="$(PREFIX)"
	mkdir -p $(PREFIX)/man/man1 $(PREFIX)/man/man3
	cp mansrc/*.1 $(PREFIX)/man/man1
	cp mansrc/*.3 $(PREFIX)/man/man3
endif

test:
	$(MAKE) -C libretroimage test
	$(MAKE) -C libzxnimage test

#include image.mk
#TARGETS=fonttotiles getpalette imagetoasm paltoasm paltoppm pbmtoshr	\
#	ppmtoscr ppmtoshc ppmtosl2 scrtoppm shctoppm shrtopbm		\
#	sl2toppm
#
#define all_t =
#all : all-$(1)
#all-$(1):
#	$(MAKE) -C $(1)
#endef
#
#$(foreach _, $(TARGETS) libzxntools, $(eval $(call all_t,$_)))
#
#.PHONY : $(TARGETS) libzxntools clean distclean install
#
#define clean_t =
#clean : clean-$(1)
#clean-$(1):
#	$(MAKE) -C $(1) clean
#endef
#
#$(foreach _, $(TARGETS) libzxntools, $(eval $(call clean_t,$_)))
#
#define distclean_t =
#distclean : clean-$(1) distclean-$(1)
#distclean-$(1):
#	$(MAKE) -C $(1) distclean
#endef
#
#$(foreach _, $(TARGETS) libzxntools, $(eval $(call distclean_t,$_)))
#
#ifeq ($(OS),Windows_NT)
#else
#install : all
#	mkdir -p $(PREFIX)/bin $(PREFIX)/libs
#	for file in $(TARGETS); do cp $$file/$$file $(PREFIX)/bin; done
#	rm -f $(PREFIX)/bin/ppmtoslr $(PREFIX)/bin/slrtoppm
#	ln -s $(PREFIX)/bin/ppmtosl2 $(PREFIX)/bin/ppmtoslr
#	ln -s $(PREFIX)/bin/sl2toppm $(PREFIX)/bin/slrtoppm
#	cp libzxntools/libzxntools.a $(PREFIX)/libs
#	-cp libzxntools/libzxntools.so $(PREFIX)/libs
#endif
