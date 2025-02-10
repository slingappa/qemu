#
# Build libvmsauth as static library that links with libmbedtls
#
subdir('lib/ext/mbedtls')
libmbedtls = get_variable('libmbedtls')

vmsauth_build_release = true

vmsauth_sources = files('lib/vmsauth_main.c',
                        'lib/auth_sw.c',
                        'target/native/vmsauth_env.c')

cc = meson.get_compiler('c')

vmsauth_cc_flags  = []
vmsauth_cc_flags += '-Wshadow'
vmsauth_cc_flags += '-Wstrict-prototypes'
vmsauth_cc_flags += '-Wsign-compare'
vmsauth_cc_flags += '-fno-asynchronous-unwind-tables'
vmsauth_cc_flags += '-fno-unwind-tables'

if vmsauth_build_release
  vmsauth_cc_flags += '-fdata-sections'
  vmsauth_cc_flags += '-ffunction-sections'
  vmsauth_cc_flags += '-DVMSAUTH_RELEASE'
else
  vmsauth_cc_flags += '-DVMSAUTH_DEBUG'
endif

cc.get_supported_arguments(vmsauth_cc_flags)

vmsauth_inc_dirs = include_directories('inc', 'lib/inc',
                                       'lib/ext/mbedtls/include')

libvmsauth = static_library('vmsauth',
                            vmsauth_sources,
                            include_directories: vmsauth_inc_dirs,
                            c_args: vmsauth_cc_flags,
                            link_with: [ libmbedtls ])

