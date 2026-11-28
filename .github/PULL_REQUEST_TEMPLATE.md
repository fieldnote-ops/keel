## Summary
- What changed and why?

## Quality Gate Checklist
- [ ] `./bin/test` passes (`100%` tests, zero QML warnings across `1280×820`, `700×860`, and `520×420`)
- [ ] New user-facing strings added to both `src/i18n/en.json` and `src/i18n/zh-CN.json` (and `plugin/i18n/` if applicable)
- [ ] Zero background daemon / zero 1 Hz `QProcess` forks added
- [ ] Visually inspected on both dark (`tokyo-night`) and light (`vellum`) themes if UI changed
