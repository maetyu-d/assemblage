# Totems II

A live-coding instrument played by stacking turned parts on a spinning foot and plugging pegs into them, with sound from SuperCollider. It follows Totems, thought about the other way round: the program is a mechanism, and running it is the mechanism turning.

![Clockwork](docs/img/clockwork.png)

![Slipping a gear under a turning drum](docs/img/first-turn.png)

Totems themselves can stand in a stack too, as parts: code, carved, turned and bent by what holds it up.

![A tune written as a totem, riding a lift cam](docs/img/carved-and-turned.png)

You need Qt 6.5 or later, CMake 3.25 or later, Ninja and a C++20 compiler. For sound, install [SuperCollider](https://supercollider.github.io). Without it Totems II runs as a silent simulation.

~~~sh
CMAKE_PREFIX_PATH=~/Qt/6.8.3 ./build.sh dev
~~~

~~~sh
open "build/dev/Totems II.app"
~~~

- [The design, and how it differs from Totems](DESIGN.md)
- [Playing Totems II](docs/guide.md)
- [Building, tests and what has been checked](BUILDING.md)
