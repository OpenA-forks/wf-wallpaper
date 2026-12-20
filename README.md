# Wallpaper plugin for Wayfire

This plugin is a simplified design of [valpackett/wf-wallpaper](https://codeberg.org/valpackett/wf-wallpaper)

#### Features
- Multiple wallpaper configurations that can target specific workspaces and display outputs.
- Overlaying semi-transparent images onto background colors
- Slideshow wallpaper change with fade transitions
- Can do fit, fill, stretch sizing

#### Image formats
- integrated support for **PNG** or **BMP** files with alpha channel
- external **JPEG** support via the `libjpeg` (`libjpeg-turbo`, `mozjpeg`, etc.)
- list of images in **TXT** format, with relative or full paths

#### Memory usage efficiency
RAM:
* each image data is loaded into an image cache shared across all configurations/workspaces.
* unused data is automatically evicted

VRAM:
* one texture (maximum two for fading effect) per output at the time.

## Configuration

wf-wallpaper uses the dynamic object support in wf-config.

You have to create sections named `wallpaper:namespace`:

```ini
plugins = wallpaper ...

# Global setting; no workspace or output intended here
[wallpaper]
color = \#434343ff
instant_switch = true            # ignoring fade effect when switching workspaces

# Specificity settings; at least one workspace or output be defined here
[wallpaper:green]
color = \#1faa4dff                # bg fill (hex format) + transparent image
path = /path/to/wallpapers/logo.png
workspaces = 1,3

[wallpaper:navy]
color = 0.0 0.0 0.502 1.0        # bg fill (float format) + transparent image
path = /path/to/wallpapers/image.png
workspaces = 2,4                 # only for 2 workspaces on all outputs

[wallpaper:slideshow]
path = /path/to/photos/list.txt  # photo-1.jpg photo-2.jpg etc line by line
outputs = HDMI-0                 # for all workspaces in this output
interval = 180                   # 3 minutes update interval
```
## Building & testing
Dependencies:
```
sudo apt install pkg-config wayfire-dev libjpeg-dev
```
Alternative way:
```
git clone --recursive https://github.com/WayfireWM/wayfire -b v0.10.1
cd wayfire/
meson setup build --prefix=/opt/wayfire10_1 -Duse_system_wlroots=disabled -Duse_system_wfconfig=disabled -Dbuildtype=release
ninja -C build install
```
before building a plugin remove `wayfire-dev` package and add to environment:
`export PKG_CONFIG_PATH=/opt/wayfire10_1/lib/x86_64-linux-gnu/pkgconfig:$PKG_CONFIG_PATH`

Prepare project:
```
cd /path/to/wf-wallpaper
meson setup build --prefix=$HOME/.local -Dplugindir="$HOME/.local/share/wayfire/plugins"
ninja -C build install
```

`--prefix=` specifies a relative installation path while preserving the directory structure defined in Wayfire’s .pc files.

`-Dplugindir` and `-Dmetadatadir` specify an user defined installation path for files, ignoring the prefix.
Use these in conjunction with `WAYFIRE_PLUGIN_PATH` and `WAYFIRE_PLUGIN_XML_PATH` env variables so that Wayfire can load the plugin.
