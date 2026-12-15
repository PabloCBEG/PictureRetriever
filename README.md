# PictureRetriever
Algorithm that allows user to automatically copy all images and videos in a directory (&amp; branches) to a folder.
*This will be done by including compiled programs (.cpp, .o) in a batchfile so as to being able to execute it from cmd window
OR
in Python*
It was finally done just by building .cpp program, getting an executable

The action includes:
1. Searching for .jpg / .jpeg / .jfif / .png / .tiff / .svg / .gif images and .mp4 / .mkv / .avi / .mov / .m4p / .m4v videos (extension case is ignored): easily extensible to other kinds of files (`mediaExtensions()` in `retriever.cpp`)
2. Creating a new folder, `todas_las_imagenes`, inside the destination directory
3. Copying all those files into the new folder

Note:
1. Added video files
2. Files with the same name and the same size are treated as duplicates and copied only once. Files with the same name but a different size are all copied; the extra ones get a `_repeated_name_<n>` suffix.
3. Won't by the moment detect equal files if they have different names. Could be added: not needed.
4. Unreadable folders are skipped, and the `todas_las_imagenes` folder itself is never searched, so the program can be run again on the same folders.

## Usage
Run `retriever.exe` and type (or paste, quotes are fine) the full path of the folder to search and the folder where `todas_las_imagenes` should be created.

## Build
```
g++ -std=c++17 -O2 -Wall -Wextra retriever.cpp -o retriever.exe
```
`retriever.exe` in this repository was cross-compiled with mingw-w64 (`x86_64-w64-mingw32-g++-posix -std=c++17 -O2 -static -s`), so it needs no extra DLLs.

## Test
```
tests/smoke_test.sh            # builds retriever.cpp with g++ and runs the checks
tests/smoke_test.sh ./retriever # or test an existing build
```

Further modifications:
1. It being able to eliminate copies of the same image or video when they've got different names.
2. Accessing image metadata in order to being able to check the shot date

*Aim: make it w Python
