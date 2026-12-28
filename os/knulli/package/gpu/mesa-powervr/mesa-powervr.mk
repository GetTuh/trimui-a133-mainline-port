################################################################################
#
# mesa-powervr
#
################################################################################

# A Mesa tree with patches/mesa applied: build.sh mounts it here
MESA_POWERVR_VERSION = tsp-gpu
MESA_POWERVR_SITE = /mesa
MESA_POWERVR_SITE_METHOD = local
MESA_POWERVR_LICENSE = MIT, SGI, Khronos
MESA_POWERVR_LICENSE_FILES = docs/license.rst
MESA_POWERVR_INSTALL_STAGING = YES
MESA_POWERVR_PROVIDES = libegl libgles libgbm

MESA_POWERVR_DEPENDENCIES = \
	host-mesa-powervr host-bison host-flex host-python-mako host-python-pyyaml \
	host-python-packaging host-python-glslang host-wayland \
	expat libdrm wayland wayland-protocols vulkan-loader zlib zstd

# softpipe: sway allocates its buffers on the display controller, which can't render
MESA_POWERVR_CONF_OPTS = \
	-Dvulkan-drivers=imagination \
	-Dgallium-drivers=zink,softpipe \
	-Dplatforms=wayland \
	-Dglx=disabled \
	-Degl=enabled \
	-Dgbm=enabled \
	-Dopengl=true \
	-Dgles1=enabled \
	-Dgles2=enabled \
	-Dglvnd=disabled \
	-Dllvm=disabled \
	-Dgallium-va=disabled \
	-Dvalgrind=disabled \
	-Dlibunwind=disabled \
	-Dzstd=enabled \
	-Dmesa-clc=system \
	-Dprecomp-compiler=system \
	-Dvideo-codecs= \
	-Dbuild-tests=false \
	-Db_ndebug=true

# The compilers for the driver's own shaders
HOST_MESA_POWERVR_DEPENDENCIES = \
	host-bison host-flex host-expat host-llvm host-libclc host-spirv-tools \
	host-spirv-llvm-translator host-zlib host-libdrm host-glslang \
	host-python-mako host-python-pyyaml host-python-packaging

HOST_MESA_POWERVR_CONF_OPTS = \
	-Dvulkan-drivers=imagination \
	-Dgallium-drivers= \
	-Dplatforms= \
	-Dglx=disabled \
	-Degl=disabled \
	-Dgbm=disabled \
	-Dopengl=false \
	-Dgles1=disabled \
	-Dgles2=disabled \
	-Dllvm=enabled \
	-Dshared-llvm=enabled \
	-Dcpp_rtti=false \
	-Dvalgrind=disabled \
	-Dlibunwind=disabled \
	-Dzstd=disabled \
	-Dmesa-clc=enabled \
	-Dinstall-mesa-clc=true \
	-Dprecomp-compiler=enabled \
	-Dinstall-precomp-compiler=true \
	-Dvideo-codecs= \
	-Dbuild-tests=false

HOST_MESA_POWERVR_TOOLS = \
	src/compiler/clc/mesa_clc \
	src/compiler/spirv/vtn_bindgen2 \
	src/imagination/pco/uscgen/pco_clc \
	src/imagination/pdsc/pdsc_precomp

HOST_MESA_POWERVR_NINJA_OPTS = $(HOST_MESA_POWERVR_TOOLS)

define HOST_MESA_POWERVR_INSTALL_CMDS
	mkdir -p $(HOST_DIR)/bin
	$(foreach t,$(HOST_MESA_POWERVR_TOOLS),\
		$(INSTALL) -m 0755 $(@D)/build/$(t) $(HOST_DIR)/bin/$(notdir $(t))$(sep))
endef

$(eval $(meson-package))
$(eval $(host-meson-package))
