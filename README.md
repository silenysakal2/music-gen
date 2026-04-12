A music generator, mostly for experimenting with number theory in music. It uses no machine learning.

# Usage

Clone the `git` repository with:

```bash
git clone https://github.com/silenysakal2/music-gen.git
```

When in the project folder, source the shell script `setup-dev.sh`. It should work in most shells on UNIX-like systems, but was only tested with Bash.

```bash
source setup-dev.sh
```

This script defines multiple functions:
- `build` to simply compile the project, using `g++`, automatically includes all the build flags
- `onlyrun` to run the generator when compiled. The usual output is a file called `sample.wav`
- `play` to play the output file `sample.wav` using `mpv` (you may not have it installed)
- `run` to run the generator, and unless it crashes, play back the output with `mpv`
- `bnor` stands for build'n'onlyrun: compiles, and unless compilation fails, also runs the generator
- `bnr` stands for build'n'run: compiles, and unless compilation fails, also runs the generator, and unless the generator crashes, plays the result
