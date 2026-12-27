# car-apps

My car apps, laid out as an [SPAppstore repository](https://github.com/aaayd/SPAppstore/blob/main/docs/repositories.md).

## Apps

- [Hello World](hello-world/README.md): shows "Hello World" when you open it.
- [Explorer](explorer/README.md): lists the functions in the unit's own libraries and saves the lists to USB.

## Layout

- `spappstore.json`: the index of apps. `"discoverable": false` keeps it off the store's Discover page.
- `packages/`: one zip or `.vbf` per app, added with SPAppstore's `tools/repo-tool.py`.
- `images/`: optional app pictures.

To install from here, open Homebrew in the car, choose **Repositories**, **Add repository**, and type
`Define-Skellyton/car-apps`. That works while this repository is public on GitHub. `discoverable: false` only keeps it
off the Discover page: anyone who knows the address can see it and add it.
