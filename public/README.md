# Yash Goyal — Static Portfolio

This is a plain HTML/CSS/JavaScript version of the portfolio design supplied in `yash-portfolio-main.zip`, adapted to run directly from the C++ HTTP server.

## Install

1. Back up your existing `public` directory if you want to keep it.
2. Extract the contents of this ZIP directly into your HTTP server's `public/` directory.
3. From the HTTP server project root, start the server:

   ```bash
   ./build/server --root ./public
   ```

4. Open `http://localhost:4221/`.

## Files

- `index.html` — portfolio page
- `style.css` — responsive layout and styling
- `script.js` — active navigation and footer year
- `assets/` — portrait and project preview images
- `favicon.svg` — site icon

No React, npm, Vite, or frontend build step is required.

## Notes

- Project descriptions and GitHub links use the information supplied for HTTP Server, AuthenSight AI, Orbit, MarkupLens, and DataMark.
- The AuthenSight accuracy figures are presented as reported figures supplied by the project owner.
- Google Fonts is an optional external dependency; system font fallbacks are included.
- Contact email, GitHub, LinkedIn and LeetCode links are retained from the supplied portfolio source.
