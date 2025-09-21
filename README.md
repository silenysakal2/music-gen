A music generator, mostly for experimenting with number theory in music. The basic idea is to have a function that gives you the amount two tones are harmonically unrelated to each other, and then generate melodies with just the right amount of unrelation.



# Plans


## Modular generation

After finishing the first prototype, separating the generator into parts: structure generator and tones generator. Structure generator could optionally be split into rhytmic structure, repetitions and *feel* structure generator. A variant of the tone generator could first prepare the harmonies, then put tones on top.


## Image-seeded generation

I want the feel of the music to somewhat resemble that of the image. Thus, calling it image-*seeded* may not be the most appropriate, but I'll stick with it :D. Also, it could have some cool name, like ISeNuMuG (**I**mage **Se**eded **Nu**mbertheory **Mu**sic **Ge**nerator).

The idea is to split the image into the three color channels. Red will then be for the structure, green for the *feel* and blue would seed the actual tones. I'll first need to come up with a predefined order for the *readers* to follow. It may or may not try to actually follow the features of the image, or it could just do like a quad tree. (Also, for simplificiation, I want the image to always be square.)

The way red will (probably) generate: I imagine each color value would be associated with a prime; the more red, the more threes and bigger, the less red, the more twos and powers of it.

The way green will (probably) generate: The more variety (that being the absolute of its first derivative) in green there is, the stronger should the emotions be (e.g. more tones). Diffirent levels of green will thenbe associated with different emotions; less green probably sadder, more green probably happier.

The way blue will (probably) generate: The more variety in red, the more complex should the music be. Also, with red in higher values, it could allow the tones to be more scattered apart, as I associate such colours with joy.


## Harmony diffuse

It would be fun if you could give weights to tones at random, and then slowly alter them by lowering weights of tones that aren't very related to the others. You could then take a weight treshold, and play every weighted-enough tones. If everything goes to plan, this will give you a chord.
