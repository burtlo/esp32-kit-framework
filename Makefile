# esp32-kit-framework: make is a thin wrapper over the kit tool (kit.cmd / kit.sh). kit help lists
# every task; make help lists these names. BOARD= is a board type (box3, tab5) or a board named
# in config/local.yaml; VARIANT=, RUN=, NOTES=, OUT=, SECONDS_LIMIT= pass through.

ifeq ($(OS),Windows_NT)
  KIT := "$(CURDIR)/kit.cmd"
  SHELL := cmd.exe
  .SHELLFLAGS := /c
else
  KIT := "$(CURDIR)/kit.sh"
endif

opt = $(if $($(1)),--$(2) "$($(1))",)
BOARD_ARGS = $(call opt,BOARD,board) $(call opt,PORT,port)
LAB_ARGS = $(BOARD_ARGS) $(call opt,VARIANT,variant) $(call opt,RUN,run) $(call opt,NOTES,notes) \
           $(call opt,SECONDS_LIMIT,seconds)

.PHONY: help install devices boards idf.check test test.kits test.tools test.labs shot report.mem \
        report.frames project.new lab.list lab.new lab.help

help:
	@$(KIT) help make

install devices boards:
	@$(KIT) $@

idf.check:
	@$(KIT) idf-check

test:
	@$(KIT) test $(if $(VERBOSE),-v,)

test.kits test.tools test.labs:
	@$(KIT) test $(subst test.,,$@) $(if $(VERBOSE),-v,)

shot:
	@$(KIT) shot $(BOARD_ARGS) $(call opt,OUT,out)

report.mem:
	@$(KIT) report mem "$(LOG)" $(call opt,JSON,json)

report.frames:
	@$(KIT) report frames "$(LOG)"

project.new:
	@$(KIT) new app "$(DEST)" $(call opt,NAME,name) $(call opt,TITLE,title)

lab.list:
	@$(KIT) lab list

lab.new:
	@$(KIT) new lab "$(NAME)" $(call opt,TITLE,title)

lab.help:
	@$(KIT) lab

lab.%.build:
	@$(KIT) lab build $* $(LAB_ARGS)

lab.%.flash:
	@$(KIT) lab flash $* $(LAB_ARGS)

lab.%.shot:
	@$(KIT) lab shot $* $(BOARD_ARGS)

lab.%.sim:
	@$(KIT) lab sim $* $(call opt,BOARD,board) $(call opt,SIZE,size)

lab.%.runs:
	@$(KIT) lab runs $*

lab.%.summary:
	@$(KIT) lab summary $* $(call opt,RUN,run)

lab.%.promote:
	@$(KIT) lab promote $* $(call opt,RUN,run) $(call opt,NOTES,notes)

lab.%.clean.runs:
	@$(KIT) lab clean-runs $*

lab.%.matrix.table:
	@$(KIT) lab matrix-table $*

lab.%.matrix:
	@$(KIT) lab matrix $* $(LAB_ARGS)

lab.%.server:
	@$(KIT) lab server $*

lab.%.test:
	@$(KIT) lab test $*

lab.%.help:
	@$(KIT) lab help $*

lab.%:
	@$(KIT) lab run $* $(LAB_ARGS)
