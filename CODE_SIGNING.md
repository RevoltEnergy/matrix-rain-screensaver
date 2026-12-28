# Code signing policy

The Matrix Rain Windows downloads are currently unsigned. We are preparing an application for free Authenticode signing through [SignPath Foundation](https://signpath.org/).

## Build and approval

[GitHub Actions](.github/workflows/windows-preview.yml) builds the Windows x64 screen saver from this repository, runs its embedded preview test, and uploads the resulting `Matrix Rain.scr` as a build artifact. The [proposed signing configuration](.signpath/windows.xml) restricts signing to that screen saver and checks its Matrix Rain product name and release version.

[RevoltEnergy](https://github.com/RevoltEnergy) is the maintainer and is responsible for commits, reviews, and release approval. The maintainer will review outside contributions and manually approve each signing request before a signed Windows release is published.

## Privacy

Matrix Rain renders the animation locally. It has no telemetry, tracking, or network features and does not transmit user information. GitHub hosts the downloads.

## Removal

Follow the [uninstall instructions](README.md#uninstall) for your operating system. The official downloads are listed on [GitHub Releases](https://github.com/RevoltEnergy/matrix-rain-screensaver/releases).
