SUMMARY = "The Onboard Debugger: process, view and Nina's part"
HOMEPAGE = "https://github.com/ivx-dev/ivx-diagnostics-plugin"
LICENSE = "Apache-2.0"
LIC_FILES_CHKSUM = "file://LICENSE;md5=86d3f3a95c324c9479bd8986968f4327"

# A build without a way to GitHub names a clone of its own.
IVX_DIAGNOSTICS_GIT ??= "github.com/ivx-dev/ivx-diagnostics-plugin.git"
IVX_DIAGNOSTICS_PROTOCOL ??= "https"
# SRCREV_hmi is the image's own commit of ivx-hmi: its lock's. IVI Core refuses a view of another interface.
# It has to be 20992fa or later (the catalogue's Beside, model.room).
SRC_URI = "git://${IVX_DIAGNOSTICS_GIT};protocol=${IVX_DIAGNOSTICS_PROTOCOL};branch=main;name=diagnostics;destsuffix=diagnostics \
           git://github.com/ivx-dev/ivx-hmi.git;protocol=https;branch=main;name=hmi;destsuffix=hmi \
           file://ivx-diagnostics.scope file://ivx-diagnostics-standin.json file://diagnostics-standin"
SRCREV_FORMAT = "diagnostics"
PV = "0.1+git"
S = "${UNPACKDIR}/diagnostics"

inherit qt6-cmake pkgconfig python3native ivx-plugin

DEPENDS = "qtbase qtbase-native qtdeclarative qtdeclarative-native theia-node artheia-native nanopb-generator-native \
           protobuf-native nanopb-runtime nlohmann-json grpc grpc-native protobuf"

# The standard codes need no word here: they are installed beside the process (in the folder below libexecdir of FILES), which finds them.
# The emulator's car. One for people says IVX_VEHICLE_KIND=vehicle, names its own table of codes, and has no stand-in.
IVX_DIAGNOSTICS_ENV ??= "IVX_VEHICLE_BROKER=127.0.0.1:55555;IVX_VEHICLE_BROKER_CA=/etc/kuksa-val/CA.pem;IVX_VEHICLE_BROKER_NAME=localhost;\
IVX_VEHICLE_BROKER_TOKEN=/etc/ivx/vehicle/ivx-diagnostics.token;IVX_DIAGNOSTICS_CODES=/usr/share/ivx/diagnostics/standin.json"
EXTRA_OECMAKE += "-DIVX_HMI=${UNPACKDIR}/hmi -DIVX_DIAGNOSTICS_STANDIN=ON '-DIVX_DIAGNOSTICS_ENV=${IVX_DIAGNOSTICS_ENV}'"

do_install:append() {
    install -D -m 0644 ${UNPACKDIR}/ivx-diagnostics.scope ${D}${sysconfdir}/ivx/vehicle/ivx-diagnostics.scope
    install -D -m 0644 ${UNPACKDIR}/diagnostics-standin ${D}${sysconfdir}/ivx/diagnostics-standin
    install -D -m 0644 ${UNPACKDIR}/ivx-diagnostics-standin.json ${D}${nonarch_libdir}/theia/tree.d/ivx-diagnostics-standin.json
}

PACKAGES = "${PN}-dbg ivx-diagnostics-stand-in ivx-diagnostics-system ${PN}"
# The plugin's package comes from the marketplace too, so it has files in the plugin's own places alone. What it may read of the vehicle is
# ivx-diagnostics-system: a bundle brings it, never the marketplace, and a car without it refuses the plugin.
SUMMARY:ivx-diagnostics-system = "What the bundle brings for the plugin diagnostics: what it may read of the vehicle"
FILES:ivx-diagnostics-system = "${sysconfdir}/ivx/vehicle/ivx-diagnostics.scope"
SUMMARY:ivx-diagnostics-stand-in = "Made-up faults and their table, for the emulator's car"
FILES:ivx-diagnostics-stand-in = "${libexecdir}/ivx/diagnostic-source-standin ${datadir}/ivx/diagnostics/standin.json \
                                  ${sysconfdir}/ivx/diagnostics-standin ${nonarch_libdir}/theia/tree.d/ivx-diagnostics-standin.json"
CONFFILES:ivx-diagnostics-stand-in = "${sysconfdir}/ivx/diagnostics-standin"
FILES:${PN} = "${datadir}/ivx/plugins/diagnostics ${libexecdir}/ivx/diagnostics ${nonarch_libdir}/tmpfiles.d/ivx-plugin-diagnostics.conf \
               ${nonarch_libdir}/theia/tree.d/ivx-diagnostics.json"
RDEPENDS:${PN} = "ivx-system-ui ivx-diagnostics-system"
# The view is in the plugin's folder, not below libdir (ivx-hmi ivi-core/README.md).
INSANE_SKIP:${PN} += "libdir"
INSANE_SKIP:${PN}-dbg += "libdir"
# The other source tree is outside of S, and its folder must not be in what is built.
DEBUG_PREFIX_MAP:append = " -ffile-prefix-map=${UNPACKDIR}/hmi=${TARGET_DBGSRC_DIR}/hmi"
