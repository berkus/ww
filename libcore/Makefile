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

sources := clock crypt eventmanager mutex socket packet \
					 jobmanager thread daemon core mmap ia descriptor
headers := clock crypt eventmanager mutex socket packet \
					 jobmanager thread daemon core mmap ia descriptor

target := libcore.a

CPP := g++
CPP_INCLUDES := -I../
LINKER := gcc

ifeq ($(MAKECMDGOALS),unopt)
CPP_FLAGS := -Wall -Werror -g3 -ggdb
CPP_DEFINES := -D_DEBUG
else
ifeq ($(MAKECMDGOALS),opt)
CPP_FLAGS := -Wall -Werror -g3 -ggdb -O3
CPP_DEFINES := -D_DEBUG
else
CPP_FLAGS := -Wall -Werror -O3
CPP_DEFINES := -DNDEBUG
endif
endif

cpps := $(foreach src,$(sources),$(src).cpp)
hpps := $(foreach src,$(headers),$(src).hpp)
objs := $(foreach src,$(sources),$(src).o)
deps := $(foreach dep,$(sources),$(dep).d)

$(target) : $(deps) $(objs)
	ar r $@ $?

%.d : %.cpp
	set -e; $(CPP) -MM -MF $@ $(CPP_FLAGS) $(CPP_DEFINES) $(CPP_INCLUDES) $<

%.$(TYPE_PREFIX)o : %.cpp
	$(CPP) -o $@ -c $< $(CPP_FLAGS) $(CPP_DEFINES) $(CPP_INCLUDES)

ifneq ($(MAKECMDGOALS),deps)
ifneq ($(MAKECMDGOALS),clean)
include $(deps)
endif
endif

.PHONY : unopt
unopt : $(target) TAGS

.PHONY : opt
opt : $(target) TAGS

.PHONY : release
release : $(target)

.PHONY : deps
deps : $(deps)

TAGS : $(cpps) $(hpps)
	etags --c++ 	$(cpps) $(hpps)

tarball :
	tar -cpjvf ww.tar.bz2 Makefile $(cpps) $(hpps)

.PHONY : clean
clean :
	-rm -f $(target) $(objs) $(deps) TAGS
