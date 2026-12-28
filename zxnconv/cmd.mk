ifneq ($(IMAGE_MK),1)
include ../image.mk
endif

TARGET := $(notdir $(CURDIR))
CMD_NAME := $(TARGET)

ifeq ($(TARGET),ppmtoscr)
CMD_FMT := FMT_SCR
CMD_DECODE := 0
endif
ifeq ($(TARGET),scrtoppm)
CMD_FMT := FMT_SCR
CMD_DECODE := 1
endif
ifeq ($(TARGET),ppmtoshc)
CMD_FMT := FMT_SHC
CMD_DECODE := 0
endif
ifeq ($(TARGET),shctoppm)
CMD_FMT := FMT_SHC
CMD_DECODE := 1
endif
ifeq ($(TARGET),ppmtomlt)
CMD_FMT := FMT_MLT
CMD_DECODE := 0
endif
ifeq ($(TARGET),mltoppm)
CMD_FMT := FMT_MLT
CMD_DECODE := 1
endif
ifeq ($(TARGET),ppmtomc)
CMD_FMT := FMT_MC
CMD_DECODE := 0
endif
ifeq ($(TARGET),mctoppm)
CMD_FMT := FMT_MC
CMD_DECODE := 1
endif
ifeq ($(TARGET),ppmtoshr)
CMD_FMT := FMT_SHR
CMD_DECODE := 0
endif
ifeq ($(TARGET),shrtoppm)
CMD_FMT := FMT_SHR
CMD_DECODE := 1
endif
ifeq ($(TARGET),ppmtosl2)
CMD_FMT := FMT_SL2
CMD_DECODE := 0
endif
ifeq ($(TARGET),sl2toppm)
CMD_FMT := FMT_SL2
CMD_DECODE := 1
endif
ifeq ($(TARGET),ppmtoslr)
CMD_FMT := FMT_SLR
CMD_DECODE := 0
endif
ifeq ($(TARGET),slrtoppm)
CMD_FMT := FMT_SLR
CMD_DECODE := 1
endif
ifeq ($(TARGET),ppmtorad)
CMD_FMT := FMT_RAD
CMD_DECODE := 0
endif
ifeq ($(TARGET),radtoppm)
CMD_FMT := FMT_RAD
CMD_DECODE := 1
endif
ifeq ($(TARGET),pptonxi)
CMD_FMT := FMT_NXI
CMD_DECODE := 0
endif
ifeq ($(TARGET),nxitoppm)
CMD_FMT := FMT_NXI
CMD_DECODE := 1
endif

OBJS := cmd.o cli.o encode.o decode.o run.o palette_io.o

all: libzxnimage $(TARGET)

$(TARGET): $(OBJS) libzxnimage
	$(CC) -o $@ $(OBJS) ../libzxnimage/libzxnimage.a -lm

cmd.o: ../zxnconv/cmd.c ../zxnconv/zxnconv.h
	$(CC) $(CFLAGS) -I../zxnconv -I../libzxnimage -DCMD_NAME='"$(CMD_NAME)"' -DCMD_FMT=$(CMD_FMT) -DCMD_DECODE=$(CMD_DECODE) -c -o $@ ../zxnconv/cmd.c

%.o: ../zxnconv/%.c ../zxnconv/zxnconv.h ../zxnconv/palette_io.h
	$(CC) $(CFLAGS) -I../zxnconv -I../libzxnimage -c -o $@ $<

libzxnimage:
	$(MAKE) -C ../libzxnimage libzxnimage.a

.PHONY : all clean distclean libzxnimage

clean :
	$(RM) $(OBJS) *~

distclean : clean
	$(RM) $(TARGET)
