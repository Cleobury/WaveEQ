# Contributing

Bug reports, profile suggestions and pull requests are welcome.

- **Bugs:** say what you did, what happened and what you expected. Include the text from **Copy report** if you can, after checking it for anything private.
- **Profiles:** attach an exported `.waveeq` file and say which game or music and which headphones it's for.
- **Code:** see [Building and testing](docs/building.md). Run `./build.sh test` before you open a pull request, and add a test when you fix a bug.

Two rules for the audio code: don't allocate memory or wait on a lock in `process`, and keep Flat bit-exact.

Contributions are under the project's [AGPL v3 licence](LICENSE.md).
