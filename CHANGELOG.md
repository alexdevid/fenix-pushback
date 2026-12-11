# Changelog

## v0.2.0

- Replaced the JavaScript/native pushback controller with a standalone WASM/SimConnect module.
- Added independent position and heading control, smooth acceleration/deceleration and adjustable speed.
- Added nose-wheel lift before movement and lowering on deactivation.
- Added pause/resume, parking brake interlock and aircraft-specific GPU/chock checks.
- Added automatic relocation of the nearby default tug without modifying aircraft or airport files.
- Refactored into separate movement, aircraft, messages and tug modules.
- Removed the toolbar panel and external JavaScript bridge dependency.

### Known limitations

- No custom visual tug or in-game notification overlay yet.
- Main wheels may rotate incorrectly with engines running.
- Chock detection is currently Fenix-specific; other aircraft may require manual equipment removal.
- iniBuilds A350 keyboard input remains unresolved.
- Default tug relocation is not scenery-aware.

## v0.1.1 (unreleased)

- Experimental replacement of the Fenix GraphQL controller with native WASM pushback events.

## v0.1.0

- Initial release.
