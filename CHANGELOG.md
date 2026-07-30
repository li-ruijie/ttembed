# Changelog

┌────────────┬─────────────────────────────────────────────────────────────────────────────────────────────┐
│ Date       │ Summary                                                                                     │
├────────────┼─────────────────────────────────────────────────────────────────────────────────────────────┤
│ 2026-07-30 │ Granted contents: read to the build jobs, without which checkout 404s now that              │
│            │ the repo is private (releases had been broken since 2026-04-20)                             │
│ 2026-07-30 │ Built .debs with dpkg-deb --root-owner-group so shipped files are owned by root             │
│            │ rather than by the runner account                                                           │
│ 2026-07-30 │ AGENTS.md: moved the changelog out of AGENTS.md into this file                              │
│ 2026-04-20 │ Repo made private, APT push flow, security notes                                            │
│ 2026-02-07 │ Initial creation                                                                            │
└────────────┴─────────────────────────────────────────────────────────────────────────────────────────────┘
