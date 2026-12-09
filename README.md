# Window Title

A VISE plugin that keeps the game's window titled **Grand Theft Auto VI**, with the game's logo as its icon.

The game names its window after its codename, "Americas", and larp writes that title again every second, with its
frame rate after it. A launcher that renames the window from outside, like Ignition, always loses that race for a
moment, so the title flips between the two. This plugin runs inside the game and changes every new title before
Windows shows it, so the window never shows "Americas".

It does the same with the window's icon. The game puts its own icon back in the top left corner, and the plugin
turns every icon the game sets into the game's logo.

## Install

The easiest way is Ignition's Mods tab: find **Window Title** and press Install.

By hand: download `window-title.asi` from [Releases](../../releases) and put it in VISE's `plugins` folder, beside
larp.exe (`bin\plugins\`) or darner.exe (`darner\plugins\`). It needs [VISE](https://github.com/letilav0/VISE).

## The taskbar

Windows names a window in the taskbar after its program, so a right-click on the game showed larp.exe with an old
icon. With Ignition 1.11.1 or later, the plugin gives the window the name Grand Theft Auto VI and Ignition's taskbar
button, and the right-click menu starts the game again through Ignition. Without Ignition, the taskbar keeps larp's name.

## The frame rate in the title

larp adds its frame rate after the title (" | larp 60 fps 16.7 ms/frame"). With Ignition, the plugin follows
Settings > "Show the frame rate in the game window's title": off takes it away, on keeps it. Without Ignition, it stays.

## Building

Run `build.cmd`. It needs the Visual Studio C++ tools and makes `out\window-title.asi`.

## Credits

- Made by zro, for [Ignition](https://github.com/zro-zro-zro-zro/Ignition).
- [VISE](https://github.com/letilav0/VISE), the mod loader, by Letilav. The plugin declares the few parts of VISE's
  C ABI it needs (MIT).

## License

[MIT](LICENSE).
