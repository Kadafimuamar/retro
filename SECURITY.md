# Security

## Reporting a vulnerability

On the project’s GitHub page, open **Security → Report a vulnerability**. If the form is unavailable, use an existing private channel to contact the maintainer. Keep vulnerability details out of public issues.

Describe the Retro version, operating system and affected operation. Include a small synthetic fixture if it helps reproduce the issue. Remove credentials, personal file paths, ROMs and saves before submitting. Keep details private while a fix is being prepared.

## Supported versions

Security fixes target the current `main` branch and the 1.0.x release series.

## Trust boundaries

Native library settings select local executables and arguments. Keep that file under your control. Use `--trust-legacy-launch` only with a legacy export you generated and inspected. Any executable selected by either configuration runs with your account permissions.

Retro reads the configured ROM directories and artwork folders, and writes progress and cover selections under its XDG configuration directory. Emulators manage their own save locations. The iiDB cover picker sends your search queries and image requests to iiDB when you use it. The API key stays in memory for the current Retro session.

External artwork previews and imports are limited to supported raster formats. Retro uses the distribution's Qt and SDL libraries. Apply security updates through your package manager. [Debian Qt Base security tracker](https://security-tracker.debian.org/tracker/source-package/qt6-base) · [Debian Qt SVG security tracker](https://security-tracker.debian.org/tracker/source-package/qt6-svg)
