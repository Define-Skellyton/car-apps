# car-apps

My car apps, laid out as an [SPAppstore repository](https://github.com/aaayd/SPAppstore/blob/main/docs/repositories.md).

## Apps

- [Hello World](hello-world/README.md): shows "Hello World" when you open it.

## Layout

- `spappstore.json`: the index of apps. `"discoverable": false` keeps it off the store's Discover page.
- `packages/`: one zip or `.vbf` per app, added with SPAppstore's `tools/repo-tool.py`.
- `images/`: optional app pictures.

`discoverable: false` does not make this repository private. Only GitHub's own visibility setting does that,
and the store cannot read a repository that is private on GitHub. Apps can still be installed from
a USB stick: see the app's own README.
