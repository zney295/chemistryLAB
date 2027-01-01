\# Phase 6.1 — Optics polish



Phạm vi: chỉ ue5\_nextgen; không cook Shipping. Mục tiêu: Sorted, High, DX12, 1920x1080, screen percentage 85%.



Flask/Beaker: quad sát facet, +0,06 mm, quay ra trước; bỏ box 3D.

FocusOutline: 8 tap smoothstep, alpha 0,68. UE 5.9 dung BL\_SCENE\_COLOR\_AFTER\_DOF tương đương BeforeTonemapping cũ.

Contact: bỏ vòng r=0,602, opacity mềm tối đa 0,24; clamp NoV sát đáy ở kính fast.

Liquid: Backlight 0,06, tán xạ theo turbidity; WaterLine trong hơn, meniscus sát mép.



Blender 5.2.1: verify\_ue5\_assets.py PASS; 36.196 vertices, 72.384 triangles, invalid/degenerate 0.



Import map: lan +Y truoc da PASS; dang reimport ban -X quay vach ve truoc, chua ket luan cho lan cuoi.

