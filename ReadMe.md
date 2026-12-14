# ofxTexturedObject

[![Build Status](https://travis-ci.org/armadillu/ofxTexturedObject.svg?branch=master)](https://travis-ci.org/armadillu/ofxTexturedObject)

High level management of on-the-fly texture loading and unloading for OpenFrameworks.

## Mipmap cache example

Run `ofxTexturedObject_example` with desktop GLFW, OpenGL 3.2 or newer and
C++17 filesystem support. The example uses `ofxDearImGui` and the version of
`ofxProgressiveTextureLoad` with `setMipmapCache()` and `setFirstDrawableMipSize()`.
If your project predates the comparison, regenerate it with the updated
[addons.make](example/addons.make)
and include [CacheComparison.cpp](example/src/CacheComparison.cpp) and the
bundled [Rubik fonts](example/bin/data/fonts/OFL-Rubik.txt).

The example starts with the largest image in `bin/data/images`. Two independent
objects request the same image with mipmaps. The left one always bypasses disk
caching. The right one can save and reuse levels 1 through N in
`bin/data/mipmapCache`. Both decode the original for level 0. Existing entries
persist across launches, so even the first run can be warm.

Both scenes start drawing at the mip whose longer edge is closest to 128
pixels. A 1024×1024 image starts at level 3 (128×128), while a 4000×2000
photo starts at level 5 (125×62). Each sharper level stays visible for at
least one update. Change `previewLongEdge` under **MIPMAP CACHE** in RemoteUI
and press **Space** to try another target. Images smaller than the target
start at full resolution.

The first load of each selection automatically repeats after 1.5 seconds.
Both objects release their GPU textures before the repeat. A five-second replay
then shows the mip levels observed on each frame. Times are the loader's
measured milliseconds from dispatch, excluding the initial image dimension scan.
The blue bars span first drawable to fully loaded. The preview label shows
the current mip level and its dimensions.

| Control | Action |
| --- | --- |
| Image menu | Select another file and run the pair twice |
| Space | Release both textures and load them again |
| First preview | Jump to the earliest recorded image on either side |
| Slow replay / Pause / slider | Play, pause or inspect a recorded instant without reloading |
| M | Switch between the comparison and the original moving objects |

In the moving scene, move the mouse to request textures in the outlined area.
Hold **T** for object state, press **R** to scatter objects or **W** to change
window mode. In RemoteUI, `useMipmapCache` and `loadMipMaps` control future
moving-scene requests. The comparison always uses mipmaps and two workers.
`comparisonUploadMs` sets their shared per-frame upload target (1 ms by default).
`cacheBudgetMiB` defaults to 100 MiB and applies to both scenes. Changing
`resizeQuality` selects a different cache key for subsequent requests.

For your own app, configure the queue before updating your textured objects.
The queue captures these settings when it receives each request.

```cpp
auto * queue = ProgressiveTextureLoadQueue::instance();
queue->setMipmapCache(ofToDataPath("mipmapCache", true), 100ULL * 1024 * 1024);
queue->setFirstDrawableMipSize(128);
object.requestTexture(TEXTURE_ORIGINAL, 0, false, true);
// Call object.update() each frame and releaseTexture() when done.
```
