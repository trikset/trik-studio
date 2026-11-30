
![GHA build status](https://github.com/trikset/trik-studio/actions/workflows/common_build.yml/badge.svg?branch=master)

# [![TRIK Studio logo from master branch](https://github.com/trikset/trik-studio/raw/master/installer/images/trik-studio-32x32.png)TRIK Studio](https://dl.trikset.com/ts/fresh)


An opensource cross-platform educational programming environment for future robotics: TRIK, Lego EV3, and other kits are supported.

## Report an issue
[Here](https://github.com/trikset/trik-studio/issues)

## Build
### How to build locally
* [Windows x32 from console](https://github.com/kleo-53/trik-studio/blob/master/BUILD.win32.en.md)
* [Linux (Ubuntu 22.04)](BUILD.linux.en.md)

### EV3 USB access on Linux

The Linux installer includes `99-ev3-usb-hid.rules` in its installation directory when Lego EV3 support is selected.
Install the rule as a root-owned udev rule, then reconnect the EV3:

```bash
sudo install -m 0644 /path/to/TRIKStudio/99-ev3-usb-hid.rules /etc/udev/rules.d/
sudo udevadm control --reload-rules
sudo udevadm trigger
```

Replace `/path/to/TRIKStudio` with the directory where TRIK Studio is installed. This grants local users read/write
access to the matching EV3 USB device.


________________________________________

## History

The TRIK Studio is based on [QReal](https://github.com/qreal/qreal) project, and long time ago it was born as a plugin named QReal::Robots. Here is obsolete [README](https://github.com/qreal/qreal) from the ancestor
