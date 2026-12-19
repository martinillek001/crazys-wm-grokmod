# Fonts of the interface

| File | Font | Used for |
|------|------|----------|
| `Inter-Regular.ttf`, `Inter-Medium.ttf`, `Inter-SemiBold.ttf`, `Inter-Bold.ttf` | [Inter](https://github.com/rsms/inter) 4.1 | Text of the new interface: tooltips, toasts, buttons, tables |
| `Cinzel-Regular.ttf`, `Cinzel-Bold.ttf` | [Cinzel](https://github.com/NDISCOVER/Cinzel) 2.0 | Titles of screens and panels |

Both fonts are licensed under the SIL Open Font License 1.1 (`Inter-OFL.txt`, `Cinzel-OFL.txt`).

A theme picks its fonts in `Resources/Interface/<theme>.xml` with the keys `ui-font`, `ui-font-medium`,
`ui-font-semibold`, `ui-font-bold` and `heading-font`. The values are file names in this folder. If a file is
missing, the theme's normal `font` is used instead.
