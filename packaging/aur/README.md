# Arch User Repository packaging

`appbridge-git/` contains the standalone VCS package that will track AppBridge's main branch.
The root PKGBUILD remains the local, non-VCS package recipe. The application is MIT licensed;
the AUR packaging files use 0BSD.

## Install before AUR publication

From an AppBridge checkout:

```sh
sudo pacman -S --needed base-devel git
cd packaging/aur/appbridge-git
makepkg -si
```

This fetches upstream main, builds with CMake/Ninja, runs the Qt tests, and installs
the executable, desktop entry, icon, and Python helper using CMake's install rules.
The VCS package conflicts with the stable `appbridge` package and provides the same package name.
The initial AUR target is x86_64; other architectures are not validated.

## Validate before publishing

```sh
sudo pacman -S --needed namcap devtools
makepkg --printsrcinfo > .SRCINFO
makepkg -Csf
namcap PKGBUILD ./*.pkg.tar.zst
```

Review namcap findings and test the launcher with a real Android device.
For a clean Arch build, use `extra-x86_64-build` when all dependencies are in official repos.

## Publish when AUR registration is available

Check [AUR](https://aur.archlinux.org/packages?K=appbridge-git) and the official Arch repositories
for naming conflicts. Register and configure an SSH key following
[ArchWiki's AUR submission guidelines](https://wiki.archlinux.org/title/AUR_submission_guidelines).

From the AppBridge repository root, after validating the recipe:

```sh
git clone ssh://aur@aur.archlinux.org/appbridge-git.git /tmp/appbridge-aur
cp packaging/aur/appbridge-git/{PKGBUILD,LICENSE,.gitignore} /tmp/appbridge-aur/
cd /tmp/appbridge-aur
makepkg -Csf
makepkg --printsrcinfo > .SRCINFO
git add PKGBUILD .SRCINFO LICENSE .gitignore
git commit -m "Initial AppBridge VCS package"
git push -u origin master
```

Do not push generated packages or source/build directories. Do not push a VCS
package update solely to bump its automatically computed version.
Once the package is published, users can install it with `paru -S appbridge-git`.

GitHub Actions validates the AUR recipe and produces a package artifact; it does
not push to the AUR or publish a GitHub release. The existing stable release
distribution remains available.
