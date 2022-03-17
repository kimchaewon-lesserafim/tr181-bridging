include makefile.inc

NOW = $(shell date +"%Y-%m-%d(%H:%M:%S %z)")

# Extra destination directories
PKGDIR = ./output/$(MACHINE)/pkg/

# helper functions - used in multiple targets
define install_to
	$(INSTALL) -D -p -m 0644 output/$(MACHINE)/$(COMPONENT).so $(1)/usr/lib/amx/$(COMPONENT)/$(COMPONENT).so
	$(INSTALL) -D -p -m 0644 output/$(MACHINE)/mod-bridging-uci.so $(1)/usr/lib/amx/bridging/modules/mod-bridging-uci.so
	$(INSTALL) -D -p -m 0644 output/$(MACHINE)/mod-bridging-ioctl.so $(1)/usr/lib/amx/bridging/modules/mod-bridging-ioctl.so
	$(INSTALL) -D -p -m 0644 output/$(MACHINE)/mod-bridging-dummy.so $(1)/usr/lib/amx/bridging/modules/mod-bridging-dummy.so
	$(INSTALL) -D -p -m 0644 output/$(MACHINE)/mod-vlan-dummy.so $(1)/usr/lib/amx/bridging/modules/mod-vlan-dummy.so
	$(INSTALL) -D -p -m 0644 odl/$(COMPONENT).odl $(1)/etc/amx/$(COMPONENT)/$(COMPONENT).odl
	$(INSTALL) -D -p -m 0644 odl/$(COMPONENT)_definition.odl $(1)/etc/amx/$(COMPONENT)/$(COMPONENT)_definition.odl
	$(INSTALL) -d -m 0755 $(1)//etc/amx/$(COMPONENT)/$(COMPONENT)_defaults
	$(INSTALL) -D -p -m 0644 odl/$(COMPONENT)_defaults/* $(1)/etc/amx/$(COMPONENT)/$(COMPONENT)_defaults/
	$(INSTALL) -D -p -m 0644 odl/$(COMPONENT)_port.odl $(1)/etc/amx/$(COMPONENT)/$(COMPONENT)_port.odl
	$(INSTALL) -D -p -m 0644 odl/$(COMPONENT)_vlan.odl $(1)/etc/amx/$(COMPONENT)/$(COMPONENT)_vlan.odl
	$(INSTALL) -D -p -m 0644 odl/$(COMPONENT)_vlanport.odl $(1)/etc/amx/$(COMPONENT)/$(COMPONENT)_vlanport.odl
	$(INSTALL) -d -m 0755 $(1)$(BINDIR)
	$(INSTALL) -D -p -m 0660 acl/admin/$(COMPONENT).json $(1)$(ACLDIR)/admin/$(COMPONENT).json
	$(INSTALL) -D -p -m 0755 scripts/$(COMPONENT).sh $(1)$(INITDIR)/$(COMPONENT)
	$(INSTALL) -D -p -m 0755 scripts/debug_bridge.sh $(1)/usr/lib/debuginfo/debug_bridge.sh
endef

define create_changelog
	@$(ECHO) "Update changelog"
	mv CHANGELOG.md CHANGELOG.md.bak
	head -n 9 CHANGELOG.md.bak > CHANGELOG.md
	$(ECHO) "" >> CHANGELOG.md
	$(ECHO) "## Release $(VERSION) - $(NOW)" >> CHANGELOG.md
	$(ECHO) "" >> CHANGELOG.md
	$(GIT) log --pretty=format:"- %s" $$($(GIT) describe --tags | grep -v "merge" | cut -d'-' -f1)..HEAD  >> CHANGELOG.md
	$(ECHO) "" >> CHANGELOG.md
	tail -n +10 CHANGELOG.md.bak >> CHANGELOG.md
	rm CHANGELOG.md.bak
endef

# targets
all:
	$(MAKE) -C src all
	$(MAKE) -C mod-bridging-uci/src all
	$(MAKE) -C mod-bridging-ioctl/src all
	$(MAKE) -C mod-bridging-dummy/src all
	$(MAKE) -C mod-vlan-dummy/src all

clean:
	$(MAKE) -C src clean
	$(MAKE) -C mod-bridging-uci/src clean
	$(MAKE) -C mod-bridging-ioctl/src clean
	$(MAKE) -C mod-bridging-dummy/src clean
	$(MAKE) -C mod-vlan-dummy/src clean

install: all
	$(call install_to,$(DEST))
	ln -sfr $(DEST)$(BINDIR)/amxrt $(DEST)$(BINDIR)/$(COMPONENT)

package: all
	$(call install_to,$(PKGDIR))
	cd $(PKGDIR) && $(TAR) -czvf ../$(COMPONENT)-$(VERSION).tar.gz .
	cp $(PKGDIR)../$(COMPONENT)-$(VERSION).tar.gz .
	make -C packages

changelog:
	$(call create_changelog)

doc:
	$(MAKE) -C doc doc

	$(eval ODLFILES += odl/$(COMPONENT).odl)
	$(eval ODLFILES += odl/$(COMPONENT)_definition.odl)
	$(eval ODLFILES += odl/$(COMPONENT)_port.odl)
	$(eval ODLFILES += odl/$(COMPONENT)_vlan.odl)
	$(eval ODLFILES += odl/$(COMPONENT)_vlanport.odl)

	mkdir -p output/xml
	mkdir -p output/html
	amxo-cg -Gxml,output/xml/$(COMPONENT).xml $(or $(ODLFILES), "")
	amxo-xml-to -x html -o output-dir=output/html -o title="$(COMPONENT)" -o version=$(VERSION) -o sub-title="Datamodel reference" output/xml/*.xml

test:
	$(MAKE) -C mod-bridging-uci/test run
	$(MAKE) -C mod-bridging-uci/test coverage
	$(MAKE) -C mod-bridging-ioctl/test run
	$(MAKE) -C mod-bridging-ioctl/test coverage
	$(MAKE) -C test run
	$(MAKE) -C test coverage

.PHONY: all clean changelog install package doc test