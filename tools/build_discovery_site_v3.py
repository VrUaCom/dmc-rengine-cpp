#!/usr/bin/env python3
"""Build the DMC Rengine discovery site with format and user-intent catalogs."""

from __future__ import annotations

import argparse
import html
import json
from pathlib import Path

import build_discovery_site as base
import build_discovery_site_v2 as v2
import site_product_catalog as product_pages
import site_guide_markdown as guide_markdown
import site_native_reader_releases as reader_releases

INTENT_WAVES = (
    base.ROOT / "site" / "intent-pages-wave2.json",
    base.ROOT / "site" / "intent-pages-wave3.json",
    base.ROOT / "site" / "intent-pages-wave4.json",
    base.ROOT / "site" / "intent-pages-wave5.json",
    base.ROOT / "site" / "intent-pages-wave6.json",
)
_V2_LOAD_MANIFEST = v2.load_manifest
_V2_RENDER_PAGE = v2.render_page
PRODUCT_CATALOG = base.ROOT / 'site' / 'tool-catalog.json'
INDEXNOW_KEY_SOURCE = base.ROOT / "site" / "6ef2bc73288e1e2b580119a4b1bfc2fa.txt"
INDEXNOW_ALLOWED_CHARS = set(
    "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-"
)


def _merge_intent_wave(site: dict, manifest_path: Path) -> dict:
    raw = json.loads(manifest_path.read_text(encoding="utf-8"))
    extra = raw.get("pages", [])
    if not isinstance(extra, list) or not extra:
        raise SystemExit(f"intent manifest contains no pages: {manifest_path}")

    pages = site.get("pages")
    if not isinstance(pages, list):
        raise SystemExit("expanded discovery manifest has no page list")

    seen = {page.get("path") for page in pages if isinstance(page, dict)}
    for page in extra:
        if not isinstance(page, dict):
            raise SystemExit(f"intent page must be an object: {manifest_path}")
        path = page.get("path")
        if path in seen:
            raise SystemExit(f"duplicate intent route in {manifest_path.name}: {path}")
        pages.append(page)
        seen.add(path)
    return site


def _append_related(page: dict, path: str, label: str) -> None:
    links = page.setdefault("related_links", [])
    if not any(isinstance(link, dict) and link.get("path") == path for link in links):
        links.append({"path": path, "label": label})


def _promote_mod_writer_gate(by_path: dict[str, dict]) -> None:
    mod_format = by_path["/formats/mod/"]
    mod_format["summary"] = (
        "The DMC3 HD MOD reverse is complete for the canonical project scope: serialized layout, "
        "runtime-facing behavior and preservation boundaries have terminal evidence states. Writer, "
        "retail NBZ and original-game acceptance remain separate capability gates."
    )

    inspect_mod = by_path["/guides/inspect-mod/"]
    inspect_mod["description"] = (
        "Open an extracted DMC3 HD MOD with DMC Native Reader Windows v1.0.0 Preview, "
        "verify geometry and structure, troubleshoot texture relationships, and keep writer claims separate."
    )
    inspect_mod["summary"] = (
        "For an already extracted DMC3 HD Collection MOD on Windows, use DMC Native Reader "
        "v1.0.0 Preview as a read-only viewer: open or drag-drop the file, verify geometry and "
        "Inspector structure, then trace textures separately if needed. The canonical MOD reverse "
        "is complete, while Preserve-Layout Writer Gate 1 and retail PNST reintegration remain "
        "separate bounded core capabilities rather than features of the viewer."
    )
    inspect_mod["sections"] = [
        {
            "heading": "Scope and prerequisites",
            "items": [
                "Scope: Devil May Cry 3: Special Edition inside Devil May Cry HD Collection, Windows x64, DMC Native Reader Windows v1.0.0 Preview; checked 2026-11-02.",
                "Start with an extracted MOD leaf resource and preserve its NBZ/PAC/PNST source path. If the bytes are still inside a container, extract the leaf first.",
                "Download the verified portable Windows package, extract it and launch DMC-Native-Reader.exe. The public application is intentionally read-only."
            ],
        },
        {
            "heading": "Open the MOD and inspect it",
            "items": [
                "Use File > Open, Ctrl+O or drag-and-drop to load the extracted .mod resource.",
                "Confirm MOD recognition, visible geometry and populated structural information; rotate, zoom and wireframe are useful checks that the parse is meaningful rather than merely accepted.",
                "Record the source path and reader version. If geometry appears but textures do not, inspect the companion/DDS/PTX relationship separately instead of treating every texture-facing identifier as one universal ID."
            ],
        },
        {
            "heading": "MOD reverse complete; viewer remains read-only",
            "items": [
                "The canonical DMC3 HD MOD reverse is complete for the defined scope, covering structure, hierarchy, transforms, mesh streams, topology, skinning, texture relationships and terminal preservation classifications.",
                "Preserve-Layout Writer Gate 1 is a separate core authoring path. Its provenance-bound no-edit corpus passes 38/38 retail MOD files with exact equality and canonical reopen, and a bounded real retail PNST reintegration receipt exists.",
                "Those writer receipts do not turn the Windows viewer into a general editor and do not prove arbitrary texture replacement, typed-IR layout synthesis, retail NBZ selection or original dmc3.exe acceptance."
            ],
        },
        {
            "heading": "Common failures and verification boundary",
            "items": [
                "Rejected file: verify that the resource is the complete MOD leaf, not its PAC/PNST parent, and do not rename unknown bytes just to force a parser.",
                "Different Blender or 3ds Max behavior is evidence about that independent implementation, not automatic proof of DMC Rengine semantics.",
                "A successful viewer session proves inspection of that resource with that reader build. It does not by itself prove writer support or in-game acceptance."
            ],
        },
    ]
    _append_related(
        inspect_mod,
        "/formats/mod/",
        "Read the reverse-complete canonical DMC3 MOD format map",
    )
    _append_related(
        inspect_mod,
        "/models/",
        "Return to the DMC3 model extraction and authoring hub",
    )

    extract_models = by_path["/guides/extract-models/"]
    extract_models["description"] = (
        "DMC3 model extraction guide connecting NBZ/PAC/PNST resources to the reverse-complete "
        "MOD contract, SCM inspection and bounded MOD authoring/reintegration gates."
    )
    extract_models["summary"] = (
        "Find and inspect DMC3 HD model resources while preserving archive/container provenance. "
        "The canonical MOD binary/runtime reverse is complete, while its writer remains deliberately "
        "bounded; SCM stays a separate scene-family authority rather than being flattened into MOD."
    )
    extract_models["sections"] = [
        {
            "heading": "From archive slot to reverse-complete MOD",
            "items": [
                "Model discovery begins in the NBZ materialization path and may cross PAC or PNST before a leaf payload can be classified as MOD, SCM or another family; physical archive and slot provenance stay attached to the result.",
                "For canonical DMC3 HD MOD resources the reverse contract is complete, covering structure, hierarchy, transforms, texture relationships, skinning, topology, post-load behavior and terminal preservation classifications.",
                "SCM remains scene-oriented and uses its own canonical parser/writer authority, so extraction should route each payload through its real family instead of flattening every geometry resource into a generic model representation."
            ],
        },
        {
            "heading": "Reverse complete, authoring still bounded",
            "items": [
                "Preserve-Layout Writer Gate 1 can apply fixed-size edits to object bounds and existing position, normal and UV data while preserving the original physical layout and rejecting unauthorized byte changes.",
                "The no-edit retail corpus passes 38/38 MOD files with exact byte/hash parity and canonical reopen, and PR #372 separately proves real retail PNST reintegration of one same-size authored MOD child.",
                "The synthetic NBZ reopen gate does not establish provenance-bound retail NBZ selection or original dmc3.exe consumption; topology/cardinality, transform, skin, material and texture-companion authoring remain separate writer gates."
            ],
        },
    ]

    models = by_path["/models/"]
    sections = models.setdefault("sections", [])
    if not any(
        isinstance(section, dict)
        and section.get("heading") == "MOD reverse complete; authoring bounded"
        for section in sections
    ):
        sections.append(
            {
                "heading": "MOD reverse complete; authoring bounded",
                "items": [
                    "DMC Rengine now treats the canonical DMC3 HD MOD reverse as complete: every relevant serialized/runtime domain has reached a terminal evidence state, including preservation-only outcomes where stronger semantics are not evidenced.",
                    "The promoted Preserve-Layout Writer Gate 1 remains intentionally narrower than the reverse contract; 38/38 provenance-bound retail MOD files pass no-edit exact parity and canonical reopen, and one authored child has real retail PNST reintegration proof.",
                    "Provenance-bound retail NBZ selection, original-game acceptance and broader transform/skin/material/texture-companion authoring remain separate gates and do not reopen the completed MOD reverse."
                ],
            }
        )
    _append_related(
        models,
        "/guides/inspect-mod/",
        "Inspect the reverse-complete MOD contract and bounded authoring gates",
    )


def _promote_post_372_model_format_truth(by_path: dict[str, dict]) -> None:
    inspect_scm = by_path["/guides/inspect-scm/"]
    inspect_scm["description"] = (
        "Open an extracted DMC3 HD SCM scene with DMC Native Reader Windows v1.0.0 Preview, "
        "verify scene structure and keep read-only viewing separate from bounded writer evidence."
    )
    inspect_scm["summary"] = (
        "For an already extracted DMC3 HD Collection SCM on Windows, use DMC Native Reader "
        "v1.0.0 Preview to inspect the scene and structural view while preserving archive/container "
        "provenance. SCM is scene-oriented and distinct from MOD; preserve_layout, deterministic "
        "canonical_rebuild and retail reintegration receipts belong to the separate core authoring stack."
    )
    inspect_scm["sections"] = [
        {
            "heading": "Scope and prerequisites",
            "items": [
                "Scope: Devil May Cry 3: Special Edition inside Devil May Cry HD Collection, Windows x64, DMC Native Reader Windows v1.0.0 Preview; checked 2026-11-02.",
                "Extract the SCM leaf from NBZ/PAC/PNST first and record the parent path or slot when available. Do not reuse MOD or DMC3 2006 assumptions.",
                "Use the verified portable Windows package. The public Native Reader is a viewer, not the repository's SCM writer UI."
            ],
        },
        {
            "heading": "Open and verify the scene",
            "items": [
                "Launch DMC-Native-Reader.exe and use File > Open, Ctrl+O or drag-and-drop to load the .scm resource.",
                "Confirm SCM recognition, visible scene geometry, populated object/mesh structure and internally coherent transforms; reopening the same bytes should produce the same inspection result.",
                "A single SCM is not necessarily the entire stage. Missing textures or other content may live in neighboring resources and should be traced separately."
            ],
        },
        {
            "heading": "Canonical SCM writer evidence is a separate gate",
            "items": [
                "The core SCM authority supports preserve_layout for source-bound same-layout edits and deterministic canonical_rebuild from typed IR with output reparse and mutation guards.",
                "The consolidated no-edit receipt covers 78 paths / 68 unique SHA-256 inputs, including 78/78 canonical rebuild + reparse and exact no-edit parity at that bounded scope.",
                "A bounded real size-changing SCM-to-PAC reintegration receipt does not establish universal stage editing, every retail SCM, arbitrary NBZ delivery or original dmc3.exe acceptance."
            ],
        },
        {
            "heading": "Common failures and verification boundary",
            "items": [
                "Rejected file: confirm that you extracted the leaf SCM rather than its PAC/PNST container and that the extension was not guessed.",
                "If a community Blender importer accepts the resource, follow that tool's own version and format contract; it does not prove first-party export or authoring support.",
                "Viewer success establishes inspection of the selected SCM with the stated reader version, not game acceptance of an edited scene."
            ],
        },
    ]

    scm_format = by_path["/formats/scm/"]
    scm_format["summary"] = (
        "Canonical SCM scene-format entry point covering structural inspection plus the bounded "
        "preserve_layout and canonical_rebuild authoring stack promoted by PR #372. The 78-path / "
        "68-unique no-edit corpus is closed at that scope; retail reintegration and original-game "
        "acceptance remain explicit open gates."
    )

    animations = by_path["/guides/animations/"]
    animations["description"] = (
        "DMC3 animation inspection guide connecting MOD hierarchy to the canonical MOT "
        "NativeReaderModuleRegistry path, parser/IR and bounded compression-3 key evaluation."
    )
    animations["summary"] = (
        "Inspect DMC3 animation relationships through MOD hierarchy and the canonical MOT module. "
        "MOT is already registered in NativeReaderModuleRegistry, while PR #372 consolidates its "
        "parser/IR and bounded key-evaluation semantics. Complete animation-player and original-game "
        "parity remain separate proof gates."
    )
    animations["sections"] = [
        {
            "heading": "Canonical MOT structural and reader path",
            "items": [
                "MOT is a canonical NativeReaderModuleRegistry member through native_reader_modules::mot(), while PR #372 consolidates structural decoding onto one modular parser/IR.",
                "The structural contract includes the MOT\\0 marker, aligned header/channel-mask extent, nine-bit channel mask, record-count/popcount relationship, bounded track extents and typed compression-2 and compression-3 key payloads.",
                "Three hash-bound real MOT payloads parse through the modular path, with unknown-compression track bytes preserved rather than normalized into invented semantics."
            ],
        },
        {
            "heading": "Bounded key evaluation versus complete player parity",
            "items": [
                "Canonical-EXE-backed recovery covers nine-channel binding traversal, signed 16-bit track start-time offsets, quantization and compression-3 linear versus cubic/Hermite segment algebra with incoming/outgoing slope orientation.",
                "The interpolation helper is an algebraic semantic recovery, not a bit-identical SSE implementation and not proof of the game's complete segment-search, cache or whole-animation player behavior.",
                "Exact segment lookup and duplicate-time handling, flag 0x2 alternate binding, other compression modes, looping, blending, full transform composition, edited MOT authoring and original-game output comparison remain open."
            ],
        },
    ]

    mot_format = by_path["/formats/mot/"]
    mot_format["summary"] = (
        "Canonical DMC3 MOT entry point: NativeReaderModuleRegistry membership, consolidated parser/IR, "
        "real-payload structural validation and bounded compression-3 key evaluation are promoted; "
        "complete player and original-game parity remain open."
    )

    status = by_path["/status/"]
    status_sections = status.setdefault("sections", [])
    status_sections.append(
        {
            "heading": "Post-PR #372 model-format reconciliation",
            "items": [
                "The canonical DMC3 HD MOD reverse is complete; MOD also has provenance-bound real retail PNST reintegration of a same-size authored child, while the synthetic MOD-to-NBZ reopen gate does not yet prove provenance-bound retail NBZ selection or original-game consumption.",
                "SCM has the selected bounded preserve_layout/canonical_rebuild stack and a 78-path / 68-unique no-edit corpus gate, while production reintegration and original-game acceptance remain open.",
                "NativeReaderModuleRegistry directly includes MOT plus SO graph, SO volume and SO link; registry membership is product integration and does not by itself grant universal semantic or writer authority."
            ],
        }
    )


def _augment_intent_graph(site: dict) -> dict:
    pages = site.get("pages")
    if not isinstance(pages, list):
        raise SystemExit("intent graph requires page list")
    by_path = {
        page.get("path"): page
        for page in pages
        if isinstance(page, dict) and isinstance(page.get("path"), str)
    }

    required = (
        "/guides/",
        "/models/",
        "/textures/",
        "/status/",
        "/formats/mod/",
        "/formats/scm/",
        "/formats/mot/",
        "/guides/extract-models/",
        "/guides/inspect-mod/",
        "/guides/inspect-scm/",
        "/guides/animations/",
        "/guides/character-models/",
        "/guides/enemy-models/",
        "/native-reader/android/",
        "/guides/vergil-model-textures/",
        "/guides/weapon-models/",
        "/guides/blender-import/",
    )
    missing = [path for path in required if path not in by_path]
    if missing:
        raise SystemExit(f"intent graph missing required routes: {missing}")

    guides = by_path["/guides/"]
    sections = guides.setdefault("sections", [])
    if not any(
        isinstance(section, dict)
        and section.get("heading") == "Character and Android viewer entry points"
        for section in sections
    ):
        sections.append(
            {
                "heading": "Character and Android viewer entry points",
                "items": [
                    "Find DMC3 character models through provenance-aware archive navigation and canonical MOD verification instead of relying on one guessed universal filename.",
                    "Use the enemy-model guide for the same typed resource pipeline across enemy assets and variants while keeping inspection distinct from authoring proof.",
                    "Use the complete Android Native Reader guide for models, stages, effects, cutscenes, collision and photo/video controls through development V142. It pins the source and separates branch features from the older downloadable APK and historical device tests.",
                ],
            }
        )
    if not any(
        isinstance(section, dict)
        and section.get("heading") == "Vergil, weapon and Blender workflows"
        for section in sections
    ):
        sections.append(
            {
                "heading": "Vergil, weapon and Blender workflows",
                "items": [
                    "Use the Vergil guide when the search starts from a character name, then verify model candidates through the same archive-to-MOD evidence path and follow texture relationships into PTX or DDS resources.",
                    "Use the weapon-model guide for Yamato, Rebellion, Beowulf, Force Edge and similar named searches without assuming that every weapon has one universal standalone MOD path.",
                    "Use the Blender-import guide to bridge extracted and identified DMC3 resources into independent community DCC tooling while keeping DMC Rengine parser/extraction claims separate from Blender importer or exporter claims.",
                ],
            }
        )
    _append_related(guides, "/guides/character-models/", "Find DMC3 character models")
    _append_related(guides, "/guides/enemy-models/", "Find and inspect DMC3 enemy models")
    _append_related(guides, "/native-reader/android/", "Read the complete Android reader guide through V142")
    _append_related(guides, "/guides/vergil-model-textures/", "Find Vergil models and textures through canonical resource evidence")
    _append_related(guides, "/guides/weapon-models/", "Find Yamato, Rebellion, Beowulf and other DMC3 weapon resources")
    _append_related(guides, "/guides/blender-import/", "Connect DMC3 extraction and inspection to community Blender workflows")

    models = by_path["/models/"]
    _append_related(models, "/guides/character-models/", "Find character models through the archive-to-MOD pipeline")
    _append_related(models, "/guides/enemy-models/", "Find and inspect enemy models")
    _append_related(models, "/native-reader/android/", "See current Android MOD and SCM viewing support")
    _append_related(models, "/guides/vergil-model-textures/", "Find Vergil model resources and associated textures")
    _append_related(models, "/guides/weapon-models/", "Find named DMC3 weapon model resources")
    _append_related(models, "/guides/blender-import/", "Continue from model extraction into community Blender import workflows")

    textures = by_path["/textures/"]
    _append_related(textures, "/native-reader/android/", "See current Android DDS and PTX viewing support")
    _append_related(textures, "/guides/dante-model-textures/", "Find Dante-related model and texture resources")
    _append_related(textures, "/guides/vergil-model-textures/", "Find Vergil-related model and texture resources")

    _append_related(by_path["/formats/mod/"], "/guides/blender-import/", "Relate canonical MOD research to community Blender import workflows")
    _append_related(by_path["/formats/scm/"], "/guides/blender-import/", "Relate canonical SCM research to community Blender import workflows")
    _append_related(by_path["/formats/mot/"], "/guides/blender-import/", "Relate MOT research to evidence-bounded Blender import workflows")

    _promote_mod_writer_gate(by_path)
    _promote_post_372_model_format_truth(by_path)
    for route in ('/', '/tools/', '/status/', '/guides/start-modding-dmc3/', '/native-reader/android/'):
        _append_related(by_path[route], '/downloads/', 'Choose a public Native Reader package for your platform')
        _append_related(by_path[route], '/capabilities/', 'Compare operation support by product, platform and version')
    for route in ('/guides/extract-nbz/', '/guides/inspect-mod/', '/guides/inspect-scm/', '/guides/extract-textures/'):
        _append_related(by_path[route], '/tools/', 'Choose the first-party tool for this DMC3 task')
        _append_related(by_path[route], '/downloads/', 'Download a verified Native Reader package when the leaf format is supported')
        _append_related(by_path[route], '/capabilities/', 'Check read, edit, write and acceptance support separately')

    for route in ('/', '/tools/', '/downloads/', '/capabilities/', '/models/', '/textures/', '/native-reader/android/', '/guides/inspect-mod/', '/guides/inspect-scm/'):
        _append_related(by_path[route], '/native-reader/', 'DMC Native Reader model, texture and animation viewer')

    # Durable entry points from existing indexable routes into the new hub.
    _append_related(by_path["/"], "/en/", "Explore the multilingual DMC Modding Hub")
    _append_related(by_path["/"], "/tools/", "Explore the verified first-party DMC Rengine tools")
    _append_related(by_path["/guides/"], "/guides/start-modding-dmc3/", "Start modding Devil May Cry 3 with the beginner guide")
    return site



# Locales are content metadata; the canonical technical truth remains in the
# repository, not in translated marketing prose.
_LOCALE_CHROME = {
    "en": ("Related research", "Canonical source", "Evidence boundary", "Open canonical GitHub source"),
    "es": ("Lecturas relacionadas", "Fuente técnica original", "Límites de las pruebas", "Abrir la fuente original en GitHub"),
    "pt-BR": ("Leituras relacionadas", "Fonte técnica original", "Limites das evidências", "Abrir a fonte original no GitHub"),
    "uk": ("Пов’язані матеріали", "Канонічне джерело", "Межі підтвердження", "Відкрити джерело на GitHub"),
    "ja": ("関連資料", "正式な技術資料", "検証範囲", "GitHub の原資料を見る"),
}
_LOCALE_EXPLANATION = {
    "es": (
        "Esta página facilita la consulta; el código, las versiones publicadas y las pruebas del repositorio son la fuente técnica principal.",
        "Leer un archivo no equivale a editarlo. Reconstruirlo no demuestra automáticamente que el juego original lo acepte. Consulta el estado actual y las pruebas."
    ),
    "pt-BR": (
        "Esta página facilita a consulta; o código, as versões publicadas e as evidências do repositório são as fontes técnicas principais.",
        "Ler um arquivo não significa editá-lo. Reconstruí-lo não prova automaticamente que o jogo original aceite o resultado. Consulte o estado atual."
    ),
    "uk": (
        "Ця сторінка допомагає орієнтуватися. Основним джерелом технічних фактів залишаються код, релізи та докази в репозиторії.",
        "Читання файлу не означає можливості редагувати його. Успішна перебудова ще не доводить, що результат приймає оригінальна гра. Перевіряйте актуальний статус."
    ),
    "ja": (
        "このページは案内用です。正確な技術情報はリポジトリ内の実装、公開版、検証資料を参照してください。",
        "ファイルを読めても編集できるとは限りません。再構築の成功だけでは元のゲームでの動作は保証されません。最新の検証状況を確認してください。"
    ),
}
_EN_SOURCE_NOTE = "This page is a public discovery and readability layer. It does not replace the repository's current implementation, status, evidence or format-specific documentation."
_EN_EVIDENCE_NOTE = "A parser is not automatically a writer. A successful writer is not automatically equivalent to Capcom's offline tools. Synthetic validation does not establish original-game behavioral equivalence."


def _render_tool_directory(document: str, page: dict, base_url: str | None) -> str:
    if page.get("path") != "/tools/":
        return document
    catalog = product_pages.load_catalog(PRODUCT_CATALOG)
    products = catalog.get("products")
    if not isinstance(products, list) or not products:
        raise SystemExit("empty first-party tool catalog")
    cards = []
    seen = set()
    for item in products:
        if not isinstance(item, dict) or item.get("id") in seen:
            raise SystemExit("invalid or duplicate first-party tool")
        seen.add(item["id"])
        name = item.get("name")
        url = item.get("repo_url")
        role = item.get("role")
        note = item.get("notes")
        status = item.get("status")
        if not all(isinstance(value, str) and value.strip() for value in (name, url, role, note, status)):
            raise SystemExit("first-party tool catalog is missing content")
        if not url.startswith("https://github.com/VrUaCom/"):
            raise SystemExit("unexpected first-party tool repository URL")
        cards.append(
            '<article class="tool-card">'
            + '<p class="tool-status">' + html.escape(status.replace("-", " ")) + '</p>'
            + '<h3>' + html.escape(name) + '</h3>'
            + '<p class="tool-role">' + html.escape(role) + '</p>'
            + '<p>' + html.escape(note) + '</p>'
            + '<a class="tool-action" href="' + html.escape(base.public_url(base_url, item['action_path']), quote=True)
            + '">' + html.escape(item['action_label']) + ' →</a>'
            + '<a rel="noopener noreferrer" href="' + html.escape(url, quote=True)
            + '">Source and project information ↗</a></article>'
        )
    marker = '<section class="content-block">'
    if marker not in document:
        raise SystemExit("tool directory injection marker missing")
    extra = '<section class="content-block"><h2>Our ecosystem tools</h2><div class="tool-grid">' + "".join(cards) + '</div></section>'
    return document.replace(marker, extra + marker, 1)


def _render_product_pages(document: str, page: dict, base_url: str | None) -> str:
    if page['path'] not in ('/downloads/', '/capabilities/', '/native-reader/'):
        return document
    catalog = product_pages.load_catalog(PRODUCT_CATALOG)
    if page.get('display_title'):
        document = document.replace('<h1>' + html.escape(page['title']) + '</h1>',
                                    '<h1>' + html.escape(page['display_title']) + '</h1>', 1)
    inventory = reader_releases.inventory_html(reader_releases.load())
    if page['path'] == '/downloads/':
        extra = inventory + product_pages.downloads_html(catalog, base.public_url(base_url, '/capabilities/'))
    elif page['path'] == '/capabilities/':
        extra = inventory + product_pages.capabilities_html(catalog, base.public_url(base_url, '/downloads/'))
    else:
        extra = ('<section class="content-block"><h2>Download or explore the project</h2>'
                 '<p><a href="https://github.com/VrUaCom/DMC-Native-Reader">GitHub repository</a> · '
                 '<a href="https://www.nexusmods.com/devilmaycryhdcollection/mods/533">Nexus Mods</a></p></section>') + inventory
        if base_url:
            url = base.public_url(base_url, '/native-reader/')
            structured = {"@context": "https://schema.org", "@type": "SoftwareApplication",
                          "name": "DMC Native Reader", "url": url,
                          "description": page['description'], "applicationCategory": "UtilitiesApplication",
                          "operatingSystem": "Android, Windows, Linux, iOS (unsigned preview)",
                          "sameAs": ["https://github.com/VrUaCom/DMC-Native-Reader",
                                     "https://www.nexusmods.com/devilmaycryhdcollection/mods/533"],
                          "downloadUrl": base.public_url(base_url, '/downloads/')}
            document = document.replace('</head>', '<script type="application/ld+json">' + json.dumps(structured).replace('<', '\\u003c') + '</script></head>', 1)
    marker = '<section class="content-block">'
    if marker not in document:
        raise SystemExit('product page insertion marker missing')
    return document.replace(marker, extra + marker, 1)


def _render_hub_invitation(document: str, page: dict, base_url: str | None) -> str:
    if page.get("path") != "/":
        return document
    intro_start = document.index('    <p class="eyebrow">', document.index('<main>'))
    intro_end = document.index('<section class="content-block">', intro_start)
    guide = html.escape(base.public_url(base_url, "/guides/start-modding-dmc3/"), quote=True)
    products = html.escape(base.public_url(base_url, "/tools/"), quote=True)
    formats = html.escape(base.public_url(base_url, "/formats/"), quote=True)
    archives = html.escape(base.public_url(base_url, "/archives/nbz/"), quote=True)
    models = html.escape(base.public_url(base_url, "/models/"), quote=True)
    textures = html.escape(base.public_url(base_url, "/textures/"), quote=True)
    languages = [
        (code, route) for code, route in (
            ("English", "/en/"), ("Español", "/es/"), ("Português", "/pt-br/"), ("Українська", "/uk/"), ("日本語", "/ja/")
        )
    ]
    links = " ".join(
        '<a href="' + html.escape(base.public_url(base_url, route), quote=True) + '">' + code + '</a>'
        for code, route in languages
    )
    invite = (
        '<section class="hub-invite" aria-labelledby="hub-invite-title">'
        '<div class="hero-copy"><p class="eyebrow"><span class="signal-dot" aria-hidden="true"></span> DMC MODDING HUB</p>'
        '<p class="hero-edition">DEVIL MAY CRY 3 · HD COLLECTION</p>'
        '<h1 id="hub-invite-title">Understand the files.<br><span>Build what comes next.</span></h1>'
        '<p class="hero-description">Explore the formats. Find the right tools. '
        'Start your next DMC3 project with research you can trace back to the source.</p>'
        '<div class="hub-actions"><a class="hub-primary" href="' + guide + '">Start modding DMC3 <span aria-hidden="true">↗</span></a>'
        '<a class="hub-secondary" href="' + products + '">Explore our tools <span aria-hidden="true">→</span></a></div>'
        '<p class="hero-footnote">Independent research. Open documentation. Platform-specific tools.</p></div>'
        '<aside class="resource-preview" aria-label="Explore DMC3 resource families">'
        '<div class="resource-preview-bar"><span class="resource-window-dots" aria-hidden="true">● ● ●</span><span>RESOURCE FIELD NOTES</span><span aria-hidden="true">↗</span></div>'
        '<div class="resource-preview-body"><p class="resource-kicker">A CLOSER LOOK INSIDE</p>'
        '<div class="resource-title">One game.<br>Layers to explore.</div>'
        '<a class="resource-row" href="' + archives + '"><span class="file-symbol" aria-hidden="true">01</span><span class="resource-row-copy"><strong>Archives &amp; containers</strong><span>NBZ / PAC / PNST</span></span><span aria-hidden="true">↗</span></a>'
        '<a class="resource-row" href="' + models + '"><span class="file-symbol" aria-hidden="true">02</span><span class="resource-row-copy"><strong>Models &amp; scenes</strong><span>MOD / SCM</span></span><span aria-hidden="true">↗</span></a>'
        '<a class="resource-row" href="' + textures + '"><span class="file-symbol" aria-hidden="true">03</span><span class="resource-row-copy"><strong>Textures</strong><span>DDS / PTX</span></span><span aria-hidden="true">↗</span></a>'
        '<a class="resource-explore" href="' + formats + '">Open the format library <span aria-hidden="true">→</span></a></div>'
        '<div class="resource-preview-footer"><span class="signal-dot" aria-hidden="true"></span> Source-linked research, format by format</div></aside>'
        '</section>'
        '<nav class="hub-locales" aria-label="Hub languages"><span>Choose your language</span>' + links + '</nav>'
        '<div class="home-intro"><p class="eyebrow">THE PROJECT</p><h2>DMC Rengine, explained.</h2>'
        '<p>' + html.escape(page['summary']) + '</p></div>'
    )
    return document[:intro_start] + invite + document[intro_end:]


_NAV_LABELS = {
    "en": ("Home", "Guides", "Tools", "Formats", "Research", "Status", "Unpacker", "Models", "Textures", "Modding", "Downloads", "Capabilities", "Menu", "Skip to content"),
    "es": ("Inicio", "Guías", "Herramientas", "Formatos", "Investigación", "Estado", "Extracción", "Modelos", "Texturas", "Modding", "Descargas", "Funciones", "Menú", "Saltar al contenido"),
    "pt-BR": ("Início", "Guias", "Ferramentas", "Formatos", "Pesquisa", "Status", "Extração", "Modelos", "Texturas", "Modding", "Downloads", "Recursos", "Menu", "Ir para o conteúdo"),
    "uk": ("Головна", "Посібники", "Інструменти", "Формати", "Дослідження", "Статус", "Розпакування", "Моделі", "Текстури", "Модифікації", "Завантаження", "Можливості", "Меню", "Перейти до вмісту"),
    "ja": ("ホーム", "ガイド", "ツール", "形式", "研究", "進捗", "展開", "モデル", "テクスチャ", "Mod制作", "ダウンロード", "対応機能", "メニュー", "本文へ移動"),
}


def _render_site_chrome(document: str, site: dict, page: dict, base_url: str | None) -> str:
    """Shared, script-free navigation; all legacy destinations remain reachable."""
    labels = _NAV_LABELS.get(page.get('locale'), _NAV_LABELS['en'])
    routes = ('/', '/guides/', '/tools/', '/formats/', '/reverse-engineering/', '/status/',
              '/unpacker/', '/models/', '/textures/', '/modding/', '/downloads/', '/capabilities/')
    valid = {item['path'] for item in site['pages']}
    links = []
    for route, label in zip(routes, labels):
        if route not in valid:
            continue
        current = page['path'] == route or (route == '/' and bool(page.get('locale')))
        parent = route != '/' and page['path'].startswith(route)
        state = ' aria-current="page"' if current else (' aria-current="location"' if parent else '')
        destination = page['path'] if route == '/' and page.get('locale') else route
        links.append((route, '<a href="' + html.escape(base.public_url(base_url, destination), quote=True)
                      + '"' + state + '>' + html.escape(label) + '</a>'))
    primary = ''.join(dict(links)[route] for route in ('/guides/', '/tools/', '/downloads/', '/formats/', '/status/') if route in dict(links))
    all_links = ''.join(link for _, link in links)
    home = html.escape(base.public_url(base_url, '/'), quote=True)
    repo = html.escape(site['repository_url'], quote=True)
    header = (
        '<header class="site-header"><div class="header-inner">'
        '<a class="brand" href="' + home + '" aria-label="DMC Rengine — ' + html.escape(labels[0], quote=True) + '">'
        '<span class="brand-mark" aria-hidden="true">D<span>/</span>R</span>'
        '<span class="brand-name">DMC Rengine<span>MODDING HUB</span></span></a>'
        '<nav class="desktop-nav" aria-label="' + html.escape(labels[-2], quote=True) + '">' + primary + '</nav>'
        '<a class="header-source" href="' + repo + '">GitHub <span aria-hidden="true">↗</span></a>'
        '<details class="mobile-menu"><summary>' + html.escape(labels[-2]) + '<span class="menu-icon" aria-hidden="true"></span></summary>'
        '<nav aria-label="' + html.escape(labels[-2], quote=True) + '">' + all_links + '</nav></details></div></header>'
    )
    start = document.index('<header class="site-header">')
    end = document.index('</header>', start) + len('</header>')
    document = document[:start] + header + document[end:]
    document = document.replace('<body>', '<body>\n<a class="skip-link" href="#main-content">' + html.escape(labels[-1]) + '</a>', 1)
    document = document.replace('<main>', '<main id="main-content" tabindex="-1">', 1)
    document = document.replace('<footer>', '<footer><div class="footer-heading"><span class="footer-brand">DMC Rengine<span> / MODDING HUB</span></span>'
                                '<a href="#main-content" aria-label="' + html.escape(labels[-1], quote=True) + '">↑</a></div><nav class="footer-nav" aria-label="' + html.escape(labels[-2], quote=True) + '">' + all_links + '</nav>', 1)
    return document


def render_page(site: dict, page: dict, base_url: str | None) -> str:
    document = _V2_RENDER_PAGE(site, page, base_url)
    if page['path'] == '/native-reader/android/':
        original = base.content_sections_html(page)
        if original not in document:
            raise SystemExit('Android guide content insertion point is missing')
        content = (base.ROOT / page['source_path']).read_text(encoding='utf-8')
        document = document.replace(original, guide_markdown.render(content, base_url), 1)
        document = document.replace('Devil May Cry 3 HD Collection · Evidence-first C++20 research',
                                    'DMC3 · HD Collection · Android manual · C++23', 1)
    document = _render_tool_directory(document, page, base_url)
    document = _render_product_pages(document, page, base_url)
    document = _render_hub_invitation(document, page, base_url)
    document = _render_site_chrome(document, site, page, base_url)
    locale = page.get("locale")
    if not locale:
        return document
    if locale not in _LOCALE_CHROME:
        raise SystemExit("unsupported hub locale")
    document = document.replace('<html lang="en">', '<html lang="' + html.escape(locale, quote=True) + '">', 1)
    chrome = _LOCALE_CHROME[locale]
    for english, localized in zip(
        ("Related research", "Canonical source", "Evidence boundary", "Open canonical GitHub source"),
        chrome,
    ):
        document = document.replace(english, localized)
    if locale in _LOCALE_EXPLANATION:
        source_note, evidence_note = _LOCALE_EXPLANATION[locale]
        document = document.replace(_EN_SOURCE_NOTE, html.escape(source_note))
        document = document.replace(_EN_EVIDENCE_NOTE, html.escape(evidence_note))
    siblings = [p for p in site["pages"] if p.get("language_group") == page.get("language_group")]
    siblings_by_locale = {p.get("locale"): p for p in siblings}
    if len(siblings_by_locale) != 5:
        raise SystemExit("localized hub must have five unique language routes")
    links = []
    switch = []
    language_names = {"en": "English", "es": "Español", "pt-BR": "Português", "uk": "Українська", "ja": "日本語"}
    for code in ("en", "es", "pt-BR", "uk", "ja"):
        sibling = siblings_by_locale.get(code)
        if sibling is None:
            raise SystemExit("missing reciprocal hub locale: " + code)
        url = base.public_url(base_url, sibling["path"])
        active = ' aria-current="page"' if code == locale else ''
        switch.append('<a lang="' + html.escape(code, quote=True) + '" hreflang="' + html.escape(code, quote=True)
                      + '" href="' + html.escape(url, quote=True) + '"' + active + '>' + language_names[code] + '</a>')
        if base_url:
            links.append('<link rel="alternate" hreflang="' + html.escape(code, quote=True)
                         + '" href="' + html.escape(url, quote=True) + '">')
    if base_url:
        links.append('<link rel="alternate" hreflang="x-default" href="'
                     + html.escape(base.public_url(base_url, siblings_by_locale["en"]["path"]), quote=True) + '">')
    document = document.replace('</head>', '    ' + ' '.join(links) + '</head>', 1)
    selector = '<nav class="language-switcher" aria-label="Choose language">' + ' '.join(switch) + '</nav>'
    document = document.replace('<main id="main-content" tabindex="-1">', '<main id="main-content" tabindex="-1">' + selector, 1)
    return document

def _publish_indexnow_key(output: Path) -> None:
    try:
        key = INDEXNOW_KEY_SOURCE.read_text(encoding="utf-8").strip()
    except OSError as exc:
        raise SystemExit(f"IndexNow key source cannot be read: {INDEXNOW_KEY_SOURCE}") from exc

    if not 8 <= len(key) <= 128:
        raise SystemExit("IndexNow key length must be between 8 and 128 characters")
    if any(char not in INDEXNOW_ALLOWED_CHARS for char in key):
        raise SystemExit("IndexNow key contains characters outside the protocol allow-list")
    if INDEXNOW_KEY_SOURCE.stem != key:
        raise SystemExit("IndexNow key filename must match the key value")

    target = output / INDEXNOW_KEY_SOURCE.name
    target.write_text(key + "\n", encoding="utf-8")
    if target.read_text(encoding="utf-8").strip() != key:
        raise SystemExit("generated IndexNow key file failed round-trip validation")


def load_manifest() -> dict:
    site = _V2_LOAD_MANIFEST()
    for manifest_path in INTENT_WAVES:
        site = _merge_intent_wave(site, manifest_path)
    site = _augment_intent_graph(site)
    return base.validate_manifest(site)


def build(output: Path, base_url: str | None) -> None:
    original_load_manifest = v2.load_manifest
    original_render_page = v2.render_page
    v2.load_manifest = load_manifest
    v2.render_page = render_page
    try:
        v2.build(output, base_url)
    finally:
        v2.load_manifest = original_load_manifest
        v2.render_page = original_render_page
    _publish_indexnow_key(output)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--output", default="_site")
    parser.add_argument("--base-url", default=None)
    args = parser.parse_args()
    build(base.ROOT / args.output, args.base_url)
