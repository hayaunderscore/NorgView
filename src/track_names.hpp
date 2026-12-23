#pragma once

/*
 * These mostly include (somewhat official) track names for specific .ptcop files
 * that don't have a proper name specified in the metadata
 *
 * Pixel why
 */

#include <string>
#include <unordered_map>

// SHA1 -> Song title
inline const std::unordered_map<std::string, std::string> ptcopTitles = {
	// Kero Blaster
	{ "11cda65d5393805b9cccca78ba85bb17617edfd7", "Calling..." },
	{ "bd10f142e0f1ecc09264c8232deddb9742dbadc3", "Data Slots" },
	{ "c028a83634463a57363b95479e66938f40861e11", "Cat & Frog Corp." },
	{ "adce21a6c34235a161fe7abfa53bf92df078538d", "It's my blaster!" },
	{ "4ad58fa310a82381d674ad292c08cee1f5c0b8d5", "Shopping Cart" },
	{ "1c55e37c0eaf104a5a9f8c91bd5be9d4ef43c787", "prothallium" },
	// { "ad33b5f7c97c8f5b14b7e80352271ec6eec672f9", "Hard Coding" }, // Already specified in the ptcop file
	{ "8cf4e1935dba7fc870b4b66a18af979c36bf1e86", "New Item!" },
	{ "33d584ed4aecaefcc0f16c87c10e4e2ad8134376", "Check 'IN Out" },
	{ "7911bea41957199b56b9a8ffb21ce604e24af125", "SUMIKAZE" },
	{ "b4e962c191b0c4ee36d2c25d29ba7e688153d884", "Relaxation" },
	{ "cd9a71e20e183686e03cad7d7a91fe1d1cb12aed", "Chemistry" },
	{ "af654124491baa5abfa26c53c1f30f1f1e6db790", "Arrival" },
	{ "7d37b7303453aa2eec3b3f427943a29a7ea71ba6", "Freeze Draft" },
	{ "c1b2878d26867ddf6657c9f719af98bb9f12ba6f", "Magic Number" },
	{ "34dd62eb8afd770c2808cc6bbe509787e2c45a81", "Time Table" },
	{ "584e0da6a1d6cd3eb16b11386cbacd6ed36c7e7b", "Number 1119" },
	{ "23bb8a15414a48adeee0c39072e1b1337edaf64c", "Train Station" },
	{ "76b852e19c92e909efab24d2f66f44225f1d2365", "Departure" },
	{ "0c4e5c6ef2a1c17e753dcfd86cf8725d2c52cbf8", "ToTo Station" },
	{ "0997eba80a0c4012291c359c4bd1c3e4949872dc", "Kaisha Man" },
	{ "ad91866c4ab115c881f14ad986942c5f5f4e1f7b", "Zombeat" },
	{ "e11469944bd056949c1b128194cdfd58c034728c", "Oyasumi" },
	{ "7125c4c1595ff3ee455245a6b47a34fed041cd4d", "Oyasumi (TV)" },
	{ "7e5128d8352cae6d8efd96a58de1c1650a75d1c8", "Change Spec" },
	{ "98dd4b46fddd2c3b7bc85095c7edf0ee7ee82aa2", "Curtain Rise" },
	{ "b469f91d76f968c818c69f573ba476e5e5e45f9a", "Credit of Kero" },
	{ "287f5b107c962aa23e40dde479b14ad54f5bae75", "True Colors Black" },
	{ "18e0f798732ca1069ae4d966a87af4788207e16c", "True Colors Black (TV)" },
	{ "82ac1e8dfb12e1b36c982bffea6552be4118a902", "Approach To Hondo" },
	{ "8b77861b07ff4f1be694386bb62c7b9f22419afb", "Enrai" },
	{ "f1ee60f5ca9f000959efecedc977cb467401e513", "Damemoji" },
	{ "9dfebd510c557af8348ca99274262f474f43d3e6", "Staff Roll" },
	{ "2add61c6b465765aba6a61226e97d6cdfbc55713", "ABYSS" },
	{ "033b7a57e8653bd9d590ed61d1b8512f67b9e1ff", "idclip" },
	{ "0bdd618e5ce53446b96c98bee6fe66eeb6f60e5d", "GLITCHCITY" },
	{ "9cf5c7365b44a5e8a501a969bdc82f705764237b", "Quiet (Arrange)" }, // Unused in the game
	// 
};
