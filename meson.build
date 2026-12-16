
project('wf-wallpaper', 'cpp',
	version: '1.0.0',
	license: 'MIT',
	default_options: ['cpp_std=c++20', 'warning_level=2'])

cc = meson.get_compiler('cpp')

wayfire = dependency('wayfire', version: '>=0.10.0')
wlroots = dependency('wlroots-0.19')
libjpeg = dependency('libjpeg', required: true)

src_list = ['src/wallpaper_plugin.cpp', 'src/lodepng/lodepng.cpp']

have_jpeg = libjpeg.found() and cc.has_header('jpeglib.h')

cdata = configuration_data()
cdata.set('HAVE_LIBJPEG', have_jpeg)
configure_file(output: 'config.h', configuration: cdata)
add_project_arguments('-DHAVE_CONFIG_H', language: 'cpp')

# take the system path from wayfire.pc — it’s an absolute path, as known to the installed Wayfire.
sys_metadir = wayfire.get_variable(pkgconfig: 'metadatadir')
sys_plugdir = wayfire.get_variable(pkgconfig: 'plugindir')
wf_prefix   = wayfire.get_variable(pkgconfig: 'prefix')

# --- plugin .so ---
plugdir = get_option('plugindir')
if plugdir == ''
	if sys_plugdir.startswith(wf_prefix)
		plugdir = sys_plugdir.replace(wf_prefix, '').strip('/')
	else
		plugdir = 'lib/wayfire'
	endif
endif

# --- metadata ---
metadir = get_option('metadatadir')
if metadir == ''
	if sys_metadir.startswith(wf_prefix)
		metadir = sys_metadir.replace(wf_prefix, '').strip('/').replace('//', '/')
	else
		metadir = 'wayfire/metadata'
	endif
endif

summary({
	'plugin .so dir' : get_option('prefix') / plugdir,
	'metadata dir'   : get_option('prefix') / metadir,
	'system metadata': sys_metadir,
	'system plugins' : sys_plugdir,
}, section: 'Installation')

plugin_wallpaper = shared_module('wallpaper',
	src_list,
	dependencies: [wayfire, wlroots, libjpeg],
	include_directories: include_directories('.'),
	install: true,
	install_dir: plugdir)

install_data('wallpaper.xml',
	install_dir: metadir)
