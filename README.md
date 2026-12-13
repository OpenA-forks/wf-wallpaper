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
* low-cost wallpaper switching if using images with identical size and color space.

## Configuration

wf-wallpaper uses the dynamic object support in wf-config.

You have to create sections named `wallpaper:namespace`:

```
plugins = wallpaper ...

[wallpaper:darkblue]
color = 0.0 0.0 0.545 1.0
path = /path/to/wallpapers/image1.png
workspaces = 1,3

[wallpaper:navy]
color = 0.0 0.0 0.502 1.0
path = /path/to/wallpapers/image2.png
workspaces = 2,4                 # only for 2 workspaces on all outputs

[wallpaper:slideshow]
path = /path/to/photos/list.txt  # photo-1.jpg photo-2.jpg etc line by line
outputs = HDMI-0                 # for all workspaces in this output
interval = 180                   # 3 minutes update interval
```
## Building & testing
Tested on **Debian 13 Trixie** with `wayfire-0.9.0` and `libjpeg62`
```
sudo apt install pkg-config wayfire-dev libjpeg-dev
```
Prepare project:
```
cd /path/to/wf-wallpaper
meson setup build --prefix=$HOME/.local -Dplugindir="$HOME/.local/share/wayfire/plugins"
ninja -C build install
```

`--prefix=` specifies a relative installation path while preserving the directory structure defined in Wayfire’s .pc files.

`-Dplugindir` and `-Dmetadatadir` specify an user defined installation path for files, ignoring the prefix.
Use these in conjunction with `WAYFIRE_PLUGIN_PATH` and `WAYFIRE_PLUGIN_XML_PATH` env variables so that Wayfire can load the plugin.
