# Changelog

## v0.4.1

- Refined the pushback workflow with explicit connection, readiness, movement, stopping and disconnection states.
- Automatically commence initial pushback when parking brakes are released after the ready announcement; Num 5 resumes a stopped pushback.
- Added contextual warnings for invalid actions and equipment or parking-brake requirements.
- Improved ground crew phrasing and differentiated information from warning notifications.
- Reduced notification duration to approximately four seconds.
- Added a three-second stand-by delay after nose lift and a farewell when the tug has travelled approximately eight metres away along its departure route.

## v0.4.0

- Added native in-game ground crew notifications for pushback status, parking brakes, ground power and wheel chocks.
- Notifications appear automatically without opening a toolbar panel or EFB app manually.
- Messages expire after approximately five seconds; repeated messages are deduplicated.
- Added an internal JavaScript notification bridge using CommBus, with no external application or simulator-file modifications.

### Known limitations

- Notification positioning and spacing are controlled by MSFS.
- Voice messages are not implemented.
- Existing aircraft compatibility and tug limitations remain unchanged.

## v0.3.0

- Added a visible pushback tug using the built-in Asobo blue or white model, selected randomly.
- Spawn the tug at the nose gear during flight initialization, with a fallback on Num 7.
- Keep the tug aligned with the aircraft before and during pushback, with animated wheels and smooth articulation on turns.
- After Num 9, lower the nose and animate tug departure: clear the nose gear, turn toward the original stand and drive back before removal.
- Tested the full visual pushback sequence with Fenix.

### Known limitations

- Visual tug compatibility on other aircraft has not yet been verified.
- Tug return route does not include obstacle avoidance; locking mechanism animation is not implemented.
- Main aircraft wheels may rotate incorrectly with engines running.
- No in-game notification overlay yet; iniBuilds A350 keyboard issue remains unresolved.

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
