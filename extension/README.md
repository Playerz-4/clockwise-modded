# Clockwise & family - Chrome extension

This folder packages the Clockwise web/WASM build as a Manifest V3 Chrome extension.

## What it does

- Injects the Clockwise WASM engine into the current web page.
- Shows a popup menu with the character list and common actions.
- Lets you bring characters onto the page, select one, and run actions (Say, Wave, Sit, Follow, Jump, Trick, Climb up/down, Revive all, Clean blood, Bye).
- Includes an **Open Studio** button for the full in-page Clockwise settings/character creator.

The full in-page right-click pet menu is still available after activation.

## Install (unpacked)

1. Open `chrome://extensions` (or Edge: `edge://extensions`).
2. Enable **Developer mode**.
3. Click **Load unpacked**.
4. Select this `extension/` folder.

## Use

1. Open a normal website (not `chrome://` pages).
2. Click the extension icon.
3. Click **Activate on this page**.
4. Click a character to bring/select them.
5. Use the action buttons.

## Notes

- The engine files in `engine/` come from the `Clockwise-web-wasm.zip` release asset (`v4.4`) of `gigachadtrey/clockwise-modded`.
- The WASM engine is large (~93 MB uncompressed) because it contains the game/art.
- Clockwise settings are stored per-site by the engine (localStorage).
- Pet AI/web-search features depend on the upstream web build's behavior and external services; this extension does not add API keys.

## Files

- `manifest.json` - extension manifest (MV3)
- `popup.html/css/js` - popup menu UI
- `content.js` - injects engine/bridge into the page
- `page-bridge.js` - page-context bridge to the WASM exports
- `engine/` - `clockwise.js` + `clockwise.wasm`
