# Build Rogue 5.3 JEC from the unpacked distribution's top directory.
# The source GNUmakefile delegates to Makefile.jec while preserving the
# 1983 Berkeley Makefile as an archival reference.
.PHONY: all info clean scorefile wizard man install uninstall dist.win dist.src
all:
	$(MAKE) -C src
info:
	$(MAKE) -C src info
clean:
	$(MAKE) -C src clean
scorefile:
	$(MAKE) -C src scorefile
wizard:
	$(MAKE) -C src wizard
man:
	$(MAKE) -C src man

# Install the game and its manual pages; saves and scores stay untouched.
install:
	$(MAKE) -C src install
uninstall:
	$(MAKE) -C src uninstall

# Package the Windows native binary when invoked from the source root.
dist.win:
	$(MAKE) -C src dist.win

# Source archive names do not include the GitHub Release tag.
# Package the current committed sources, or an unpacked source tree.
dist.src:
	@sh scripts/make-dist-src.sh
