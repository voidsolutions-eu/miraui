# Pictures
From a file, or one that was dropped or pasted. PNG, JPEG, BMP, and of a GIF the first one:
```cpp
widgets::picture("holiday.jpg", { 320.f, 240.f });

widgets::list("Photos", (int)photos.size(), [&](int i) {
    if (widgets::picture(photos[i], { -FLT_MIN, 135.f }, { .how = widgets::picture_fills, .button = true }))
        open(photos[i]);
}, { .min_width = 180.f }); // as many next to each other as there's room for
```
![a folder full of photos](../assets/preview_pictures.jpg)

It's read on other threads and fades in when it's there. Photos are the right way up, however the camera was held. The size is the room it has: it's as large as it goes in there (`picture_fits`), in the middle of it (`picture_inside`) or over all of it, cut off where it's longer (`picture_fills`). A 0 is as much as it needs. Its edge, the place where one is missing and how fast it comes are in the theme (`picture`).

* **Any number of them:** each is made for the size it's shown at. A photo with 12 million pixels takes 0.1 MB as a small picture instead of 48, and it's read in 0.05 s, twice as fast as all of it. A page with 36 of them is there after half a second, and while hundreds are scrolled by, no frame takes longer than about 1 ms. What went by before it was read isn't read anymore. The ones that don't show stay up to `resources::pictures::budget`, 256 MB of textures.
* **Another size:** what's there is drawn larger or smaller while the size changes, and a sharp one takes its place when it stays.
* **Files that change:** `resources::pictures::changed(path)` reads one again, and shows what it was until then.
* **In your own drawing:** `resources::pictures::get(path, size).texture` works with any draw list and in shaders. It says how large the picture is too, and one that's asked for before it's needed is there when it is.
* **In a test** they're there in the first frame.

An app that shows none doesn't have any of this in its executable. `examples/pictures/` (`build/celos_pictures ~/Pictures`) shows a folder and one of its pictures large, in 90 lines.

## Images in the executable
They're PNGs, decoded with [stb_image](https://github.com/nothings/stb) (`external/stb/`, built for PNG only and without file access) by `resources::images::add(name, data, size)` on another thread. Added before `platform::create()`, they're decoded while the window is made. `widgets::image(name, size, rounding)` draws one as an item, `resources::images::get(name).texture` is for a draw list's `image()`.

## Textures of your own
`platform::create_texture()` makes one from pixels, `update_texture()` changes a part of it, for a video or a live picture. `platform::create_mask()` makes a white one from its alpha only, a quarter of the size, for shapes that get their color when they're drawn. None of them wait for the graphics card, and a texture can be replaced or destroyed in the frame that draws it.

For pixels that take a while, from a file in another format for example, give it a function. It runs on another thread, so it should only use what it brings along:
```cpp
t_texture cover = platform::create_texture(width, height, [file] { return my_decoder(file); }); // a std::vector<unsigned char>, 4 bytes per pixel
```

When the graphics device is lost while the app runs (the driver was updated or restarted), the next frame makes it again with everything that was on it, and a texture keeps its `t_texture`. `platform::create_texture()` keeps a copy of the pixels for that, or calls the function again. For big ones pass `keep` as false and fill them again in `platform::on_device_restored`. `platform::lose_device("trying it")` shows what an app does then.
