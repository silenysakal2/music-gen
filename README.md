A music generator, mostly for experimenting with number theory in music.



# Plans


## Modular generation

After finishing the first prototype, separating the generator into parts: structure generator and tones generator. Structure generator could optionally be split into rhytmic structure, repetitions and *feel* structure generator. A variant of the tone generator could first prepare the harmonies, then put tones on top.


## Image-seeded generation

I want the feel of the music to somewhat resemble that of the image. Thus, calling it image-*seeded* may not be the most appropriate, but I'll stick with it :D. Also, it could have some cool name, like ISeNuMuG (**I**mage **Se**eded **Nu**mbertheory **Mu**sic **Ge**nerator).

The idea is to split the image into the three color channels. Red will then be for the structure, green for the *feel* and blue would seed the actual tones. I'll first need to come up with a predefined order for the *readers* to follow. It may or may not try to actually follow the features of the image, or it could just do like a quad tree. (Also, for simplificiation, I want the image to always be square.)

The way red will (probably) generate: I imagine each color value would be associated with a prime; the more red, the more threes and bigger, the less red, the more twos and powers of it.

The way green will (probably) generate: The more variety (that being the absolute of its first derivative) in green there is, the stronger should the emotions be (e.g. more tones). Diffirent levels of green will thenbe associated with different emotions; less green probably sadder, more green probably happier.

The way blue will (probably) generate: The more variety in red, the more complex should the music be. Also, with red in higher values, it could allow the tones to be more scattered apart, as I associate such colours with joy.



# Credits & license


#### `g++`, GNU/Linux, Vim
Huge thanks to the creators of `g++`, GNU/Linux and Vi Improved, you made developement just so much more convinient.

#### RapidXML
Future thanks to the creators of RapidXML I'm planning to use for assignment XML parsing.

---

Oh, and the license? It's GNU GPLv3.
