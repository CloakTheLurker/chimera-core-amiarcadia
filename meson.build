# chimera-core-amiarcadia: AmiArcadia (the WinArcadia/DroidArcadia
# Signetics 2650 console
# engine (extern/amiarcadia, pinned), in miniBox's sandbox, as a Chimera
# core. Only the console machine files are compiled; waterbox/platform.c is
# the platform layer (upstream's android.c is not built), and
# waterbox/cinterface.cpp is what Chimera calls. Both flavours compile the
# SAME sources; only emulibc.h differs (waterbox/native-shim for the
# reference).
#
# Native reference build (run-native + run-wbx under the build directory):
#     meson setup build/meson-native -Dminibox_dir=<miniBox> && ninja -C build/meson-native
# Guest (core.wbx) build via the cross file waterbox/setup-guest.sh writes
# (needs miniBox's C++ guest toolchain, build/meson-cpp):
#     sh waterbox/setup-guest.sh -m <miniBox> && ninja -C build/meson-guest core.wbx
project('chimera-core-amiarcadia', ['c', 'cpp'],
  default_options: ['c_std=gnu11', 'cpp_std=gnu++17', 'optimization=2', 'debug=false', 'warning_level=0'])

up = 'extern/amiarcadia/DroidArcadia/app/src/main/cpp'

# the submodule pin is upstream as it is; the patches are laid over it
# (waterbox/apply-patches.sh does nothing to a tree that has them)
run_command(files('waterbox/apply-patches.sh'), check: true)

mb = get_option('minibox_dir')
if mb == ''
  mb_candidate = meson.current_source_dir() / '/mnt/c/chimera-csx/extern/chimera-common-minibox'
  if import('fs').is_dir(mb_candidate)
    mb = mb_candidate
  else
    error('pass -Dminibox_dir=<miniBox checkout>')
  endif
endif

defs = ['-DNDEBUG', '-DLIBRETRO']
flags = ['-fwrapv', '-fno-strict-aliasing', '-ffp-contract=off']
add_project_arguments(defs + flags, language: ['c', 'cpp'])

inc = include_directories('waterbox', up)

core_sources = files(
  'waterbox/cinterface.cpp',
  'waterbox/platform.c',
  up / '2650.c',
  up / 'arcadia.c',
  up / 'pvi.c',
  up / 'interton.c',
  up / 'elektor.c',
)

if meson.is_cross_build()
  mbdir = meson.get_external_property('minibox_dir')
  mbuild = meson.get_external_property('minibox_build')
  sr = meson.get_external_property('guest_sysroot')

  executable('core', core_sources,
    name_suffix: 'wbx',
    include_directories: inc,
    link_args: [
      '-static', '-no-pie',
      '-Wl,--eh-frame-hdr', '-Wl,-O2', '-Wl,--no-relax', '-Wl,-z,stack-size=8388608',
      '-T', mbdir / 'source/guest/linkscript.T',
      '-Wl,-u,pthread_once', '-Wl,-u,pthread_cond_wait',
      '-Wl,-u,pthread_cond_broadcast', '-Wl,-u,pthread_key_create',
      '-Wl,-u,pthread_mutexattr_init', '-Wl,-u,pthread_mutexattr_settype',
      '-Wl,-u,pthread_mutexattr_destroy',
      mbuild / 'source/guest/cxxglue.c.o',
      mbuild / 'source/guest/emulibc.c.o',
      '-L' + sr / 'lib', '-lstdc++', '-lgcc', '-lgcc_eh', '-lc'])
else
  m = meson.get_compiler('c').find_library('m', required: false)
  executable('run-native', core_sources + files('waterbox/run-native.c'),
    include_directories: [include_directories('waterbox/native-shim'), inc],
    c_args: ['-I' + mb / 'source/guest/include', '-I' + mb / 'extern/jsmn'],
    cpp_args: ['-I' + mb / 'source/guest/include', '-I' + mb / 'extern/jsmn'],
    dependencies: [m])

  mbhost = mb / 'build/meson-linux/source/host'
  executable('run-wbx', files('waterbox/run-wbx.c'),
    c_args: ['-I' + mb / 'source/host'],
    link_args: [mbhost / 'libminiboxhost.so'],
    build_rpath: mbhost)
endif
