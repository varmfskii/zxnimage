ifneq ($(IMAGE_MK),1)
include ../image.mk
endif

TGTS=libzxnimage3.so
all : $(TGTS)

install: all
	mkdir -p $(PREFIX)/lib/
	$(CP) $(TGTS) $(PREFIX)/lib/

libzxnimage3.so : $(OBJS:%=dynamic/%)
	$(CC) -shared -o $@ $^

dynamic/%.o : %.c zxnimage3.h zxn_priv.h
	$(CC) -c $(CFLAGS) -fPIC -o $@ $<

.PHONY : clean distclean all

clean :
	$(RM) $(OBJS:%=dynamic/%) *~

distclean : clean
	$(RM) $(TGTS)
