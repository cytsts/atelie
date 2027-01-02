# Ateliê

An open editor for making 2D and 3D games for desktop Linux and Android, working side by side with Blender, painting programs and AI agents. "Ateliê" is Portuguese
for "artist's studio".

> **Status:** version 0.5.0, Linux only. The editor already makes a whole 2D game, from new project to package, and eleven demos are ready. 3D is
> still experimental, and Android comes later.

![The example scene at dawn, noon, dusk and night](docs/imagens/ola.jpg)

To see it on Linux, with a Vulkan 1.1 graphics card: `cmake -S . -B build -G Ninja && cmake --build build && build/ola/ola`

![A valley in the morning and at night; the living room of its house in the afternoon and at night](docs/imagens/cenas.jpg)

`build/cenas/cenas` opens two 3D test scenes you can walk through, at any hour of the day. All of their art is made by code; nothing was downloaded.

## The idea

This is where the project is going; the [roadmap](ROTEIRO.md) says what is ready.

- **Blender alongside.** Blender runs next to the engine and hands the piece over in memory. Today this is a library and an example, not yet in the editor.
- **Paint where you like.** Krita, GIMP or PhotoCraft: save the texture and the scene updates.
- **Real agents.** Claude, Codex, DeepSeek and others work on the same scene as you, and everything they do can be undone.
- **A small engine of its own,** built on The Forge. The editor runs on Linux only; games will ship to desktop Linux and Android.
- **Eleven small games to learn from,** from tic-tac-toe to a little RPG, documented in Brazilian Portuguese.

The project is MIT licensed. Its documents are in Portuguese, but issues and pull requests in English or Spanish are welcome.
Contributions written with AI are welcome too, as long as you say so and answer for them.

We believe in the peaceful, plural and cooperative nature of humanity. We do not support wars, massacres, genocide, racism, xenophobia or
gender discrimination. See the [code of conduct](CODE_OF_CONDUCT.md), [how to contribute](CONTRIBUTING.md) and the [roadmap](ROTEIRO.md).
