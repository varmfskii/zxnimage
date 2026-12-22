ifneq ($(IMAGE_MK),1)
include ../image.mk
endif

TGTS=libzxnimage3.a
all : $(TGTS)

install: all
	mkdir -p $(PREFIX)/lib/
	$(CP) $(TGTS) $(PREFIX)/lib/

libzxnimage3.a : $(OBJS:%=static/%)
	$(RM) -f $@
	$(AR) cr $@ $^

static/%.o : %.c zxnimage3.h zxn_priv.h
	$(CC) -c $(CFLAGS) -o $@ $<

.PHONY : clean distclean all

clean :
	$(RM) $(OBJS:%=static/%) *~

distclean : clean
	$(RM) $(TGTS)
