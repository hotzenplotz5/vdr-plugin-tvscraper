# TVScraper development

This repository imports the original Codeberg upstream with its history.
Keep upstream-compatible patches focused; preserve the service API, data,
configuration and existing ownership. Read this file, README.md, the
relevant source and PERFORMANCE.md before changes. Do not edit AGENTS.md
without maintainer permission. No new runtime gates, permissions, services,
database schemas or broad refactoring without explicit approval.
Build/test unprivileged, distinguish local tests, CI, package and real VDR
evidence. Do not install or restart a production VDR without authorization.
Use the existing branch and small verified commits; no force pushes.
Upstream: https://codeberg.org/MarkusE/vdr-plugin-tvscraper
