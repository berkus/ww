#
#Copyright (c) 2004 Andrew Walrond
#
#Permission is hereby granted, free of charge, to any person obtaining a copy of this software
#and associated documentation files (the "Software"), to deal in the Software without restriction,
#including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense,
#and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so,
#subject to the following conditions:
#
#The above copyright notice and this permission notice shall be included in all copies or substantial
#portions of the Software.
#
#THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT
#LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
#IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY,
#WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
#SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
#

sources := ww
headers :=
target := ww
subtargets := core

#WHEN YOU CHANGE THE VERSION, REMEMBER TO CHANGE www/home.html as well!
MAJOR_VERSION := 2
MINOR_VERSION := 28

CPP := g++
CPP_INCLUDES := -I../ -I./
LINKER := gcc

CPP_FLAGS := -Wall -Werror
CPP_DEFINES := -DMAJOR_VERSION=$(MAJOR_VERSION) -DMINOR_VERSION=$(MINOR_VERSION)
LINKER_FLAGS := -L../libcore -L./libcore -lcore -lstdc++ -lpthread -lcrypto

ifeq ($(MAKECMDGOALS),unopt)
CPP_FLAGS := $(CPP_FLAGS) -g3 -ggdb
CPP_DEFINES := $(CPP_DEFINES) -D_DEBUG
LINKER_FLAGS := $(LINKER_FLAGS) -g3 -ggdb
else
ifeq ($(MAKECMDGOALS),opt)
CPP_FLAGS := $(CPP_FLAGS) -g3 -ggdb -O3
CPP_DEFINES := $(CPP_DEFINES) -D_DEBUG
LINKER_FLAGS := $(LINKER_FLAGS) -g3 -ggdb
else
CPP_FLAGS := $(CPP_FLAGS) -O3
CPP_DEFINES := $(CPP_DEFINES) -DNDEBUG
endif
endif

cpps := $(foreach src,$(sources),$(src).cpp)
hpps := $(foreach src,$(headers),$(src).hpp)
objs := $(foreach src,$(sources),$(src).o)
deps := $(foreach dep,$(sources),$(dep).d)

members := $(foreach src,$(cpps) $(hpps) Makefile INSTALL README,ww/$(src))

$(target) : $(objs) $(subtargets)
	$(LINKER) -o $@ $(objs) $(LINKER_FLAGS)

%.d : %.cpp
	set -e; $(CPP) -MM -MF $@ $(CPP_FLAGS) $(CPP_DEFINES) $(CPP_INCLUDES) $<

%.$(TYPE_PREFIX)o : %.cpp Makefile
	$(CPP) -o $@ -c $< $(CPP_FLAGS) $(CPP_DEFINES) $(CPP_INCLUDES)

ifneq ($(MAKECMDGOALS),deps)
ifneq ($(MAKECMDGOALS),clean)
ifneq ($(MAKECMDGOALS),tarball)
include $(deps)
endif
endif
endif

.PHONY : unopt
unopt : $(target) $(deps) TAGS

.PHONY : opt
opt : $(target) $(deps) TAGS

.PHONY : release
release : $(target) $(deps)
	strip ww

.PHONY : deps
deps : $(deps) $(subtargets)

TAGS : $(cpps) $(hpps)
	etags --c++ 	$(cpps) $(hpps)

.PHONY : clean
clean :  $(subtargets)
	-rm -f $(target) $(objs) $(deps) TAGS

core :
	[ -d libcore ] && cd libcore || cd ../libcore && $(MAKE) $(MAKECMDGOALS)

.PHONY : tarball
tarball :
	rm -rf /tmp/ww-$(MAJOR_VERSION).$(MINOR_VERSION)
	mkdir  /tmp/ww-$(MAJOR_VERSION).$(MINOR_VERSION)
	mkdir  /tmp/ww-$(MAJOR_VERSION).$(MINOR_VERSION)/www
	mkdir /tmp/ww-$(MAJOR_VERSION).$(MINOR_VERSION)/libcore
	cp README INSTALL Makefile ww.cpp /tmp/ww-$(MAJOR_VERSION).$(MINOR_VERSION)
	cp www/{*.html,*.css} /tmp/ww-$(MAJOR_VERSION).$(MINOR_VERSION)/www
	cp ../libcore/{Makefile,*.cpp,*.hpp} /tmp/ww-$(MAJOR_VERSION).$(MINOR_VERSION)/libcore
	tar --directory /tmp -cpjhvf ww-$(MAJOR_VERSION).$(MINOR_VERSION).tar.bz2 ww-$(MAJOR_VERSION).$(MINOR_VERSION)
