# Skeleton data

`skeleton.json`, and the copies of it inside `dist/index.html` and the Android asset `asg.html`, the formulas fitted to it in `../body/ada.bones` and `../body/male.bones`, and the maps between its two copies in `../body/male.mould`, are adapted from BodyParts3D 4.0. They are not covered by the MIT license of this repository.

**BodyParts3D, © The Database Center for Life Science licensed under CC Attribution 4.0 International**

- Source: https://dbarchive.biosciencedbc.jp/en/bodyparts3d/
- License of the database: https://dbarchive.biosciencedbc.jp/en/bodyparts3d/lic.html
- License text: https://creativecommons.org/licenses/by/4.0/

Changes made by `skeleton.py`: bones, teeth, costal cartilages and intervertebral disks were selected, simplified to about 49,000 triangles, rotated to the axes of the inspector, and moved, turned and scaled to fit the Ada and LSG 0 bodies. Paired bones keep the left scan, which the page mirrors. `body/make_bones.py` took each bone at full detail, lightly smoothed it, put it in the same place and turned it into a smooth distance function. Names were translated into Ukrainian. The page also reshapes the bones with the DNA sliders.

Keep this credit when you redistribute the file or a page built from it.
