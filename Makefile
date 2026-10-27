CC=zcc
LD=zcc

EMU?=gearsystem.exe
DEVKITSMS_BASE=../devkitSMS
SMSLIB_BASE=$(DEVKITSMS_BASE)/SMSlib
SMSLIB_INCDIR=$(SMSLIB_BASE)/src

# Set GG=1 to build for Game Gear (e.g. make GG=1)
GG ?= 0

TARGET=+sms
PEEP_OPTIONS=-custom-copt-rules=$(SMSLIB_INCDIR)/rules.copt
ifeq ($(GG),1)
CONFIG=-DTARGET_GG
SUBTYPE=-subtype=gamegear
SMSLIB_NAME=SMSlib_GG
ROM_EXT=gg
TILE_OPTS=--gamegear
else
CONFIG=-DVDPTYPE_DETECTION
SUBTYPE=
SMSLIB_NAME=SMSlib
ROM_EXT=sms
endif

# Objects, converted assets and the SMSlib copy are kept per target, because
# SMS and GG palettes differ.
OBJDIR=obj-$(ROM_EXT)
SMSLIB_LIB=$(OBJDIR)/z$(SMSLIB_NAME).lib

CFLAGS=$(TARGET) $(SUBTYPE) $(CONFIG) $(PEEP_OPTIONS) -compiler=sdcc -SO3 -O3 -I$(SMSLIB_INCDIR)
ASFLAGS=$(TARGET) $(SUBTYPE) -Ca-I$(OBJDIR)
LDFLAGS=$(TARGET) $(SUBTYPE) $(CONFIG) -pragma-redirect:fputc_cons=_SMS_putchar -m -L$(OBJDIR) -lz$(SMSLIB_NAME) -create-app

PROGNAME=shooter
ASRC=$(wildcard *.asm)
SRCS=$(wildcard *.c)
HDRS=$(wildcard *.h)
OBJS=$(patsubst %.c,$(OBJDIR)/%.o,$(SRCS)) $(patsubst %.asm,$(OBJDIR)/%.o,$(ASRC))
ASSETS=ship left_ship right_ship missile
ASSET_FILES=$(foreach a,$(ASSETS),$(OBJDIR)/$(a).tiles $(OBJDIR)/$(a).pal)
ROM=$(PROGNAME).$(ROM_EXT)

.PHONY: all dis clean distclean run smslib

all: $(ROM)

dis: all
	z88dk-dis -x $(PROGNAME).map $(ROM) | less

run: all
	$(EMU) $(ROM)

$(OBJDIR):
	mkdir -p $@

$(OBJDIR)/%.o: %.c $(HDRS) | $(OBJDIR)
	$(CC) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/ship.o: ship.asm $(ASSET_FILES) | $(OBJDIR)
	$(CC) $(ASFLAGS) -c -o $@ $<

$(ROM): $(OBJS) $(SMSLIB_LIB)
	$(LD) $(LDFLAGS) -o $@ $(OBJS)

# Always run the SMSlib sub-make so library source changes are picked up; the
# copy only happens (and the ROM only relinks) when the library changed.
# SMSlib compiles its shared objects once for both libs and adds -DTARGET_GG to
# the GG-specific ones itself, so CONFIG must not include TARGET_GG here.
smslib:
	@echo "Building SMSlib for z88dk"
	$(MAKE) -C $(SMSLIB_INCDIR) CC=zcc CONFIG+=-DVDPTYPE_DETECTION

$(SMSLIB_LIB): smslib | $(OBJDIR)
	@cmp -s $(SMSLIB_INCDIR)/$(SMSLIB_NAME).lib $@ || cp $(SMSLIB_INCDIR)/$(SMSLIB_NAME).lib $@

$(OBJDIR)/%.tiles $(OBJDIR)/%.pal: %.png sms_converter.py | $(OBJDIR)
	./sms_converter.py --tile8x16 --remove-blank --no-map --nomirror $(TILE_OPTS) $< $(OBJDIR)/$*

clean:
	rm -rf obj-sms obj-gg
	rm -f *.o *.bin *.sms *.gg *.map *.pal *.tiles

distclean: clean
	$(MAKE) -C $(SMSLIB_INCDIR) CC=zcc clean
