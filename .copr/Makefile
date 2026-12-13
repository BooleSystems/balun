# SPDX-License-Identifier: GPL-3.0-or-later
# COPR builds Balun with the "make_srpm" method: it checks out the repository
# and runs `make -f .copr/Makefile srpm outdir=... spec=...`. The source
# tarball is made from the checkout itself, so a COPR build is always the
# commit it was asked for. The BooleOS source the spec also needs (Source1,
# for the programs behind the app menu entries) comes from GitHub.

spec    ?= packaging/rpm/balun.spec
outdir  ?= $(CURDIR)
top     := $(shell git rev-parse --show-toplevel)
version := $(shell sed -n 's/^Version: *//p' $(top)/packaging/rpm/balun.spec)
booleos := $(shell sed -n 's/^%global booleos_version *//p' $(top)/packaging/rpm/balun.spec)

srpm:
	command -v git >/dev/null || dnf -y install git
	command -v curl >/dev/null || dnf -y install curl
	git config --global --add safe.directory $(top)
	mkdir -p $(outdir)
	git -C $(top) archive --format=tar.gz --prefix=balun-$(version)/ \
	    -o $(outdir)/balun-$(version).tar.gz HEAD
	curl -sSfL -o $(outdir)/BooleOS-$(booleos).tar.gz \
	    https://github.com/BooleSystems/BooleOS/archive/v$(booleos)/BooleOS-$(booleos).tar.gz
	rpmbuild -bs $(top)/packaging/rpm/balun.spec \
	    --define "_sourcedir $(outdir)" --define "_srcrpmdir $(outdir)"

.PHONY: srpm
