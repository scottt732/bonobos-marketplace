# BonobOS Marketplace

The official apps for devices with [BonobOS](https://github.com/xlinx-net/bonobos).

| App | |
|---|---|
| Timers | Several kitchen timers at once |
| Convert | Teaspoons, cups, grams and more |
| xlinx | Pictures, lists and videos of websites on the dial. [Needs xlinx](https://github.com/xlinx-net/bonobos/blob/main/docs/xlinx.md) on a computer |
| Arxenal | For app makers: every component of [Arxenal](https://github.com/xlinx-net/bonobos/blob/main/sdk/arxenal/README.md) to try |

Devices accept this marketplace from the start. Its key has the code `43D0 4255 47E0 869C`.

## Install without the Marketplace app

    ./store install             build all apps and send them to your device
    ./store install timers      only one

You need [uv](https://docs.astral.sh/uv/getting-started/installation), and a signing key of your own (`./store key`). The
device asks once before it accepts your key, and takes apps with the same name only after the official ones are removed.
Allow your computer first: open Settings > System > Update on the device, and run `./store pair <address of the device>`.

## Work on an app

    ./store check               look for mistakes in the files around the code
    ./store test                run the tests of the apps
    ./store build --test-key    see if they build

See [CONTRIBUTING](CONTRIBUTING.md) and [how apps work](https://github.com/xlinx-net/bonobos/blob/main/docs/apps.md).

## Make your own marketplace

Start from [the template](https://github.com/xlinx-net/bonobos-marketplace-template). It can be private. If it is public and
you want others to find it, add it to [`marketplaces.json`](marketplaces.json) in a pull request. Being on that list is not
an endorsement: **apps can do anything the firmware can**, and nobody here checks those of others.

## License

[Apache 2.0](LICENSE)
