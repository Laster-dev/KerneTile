#!/usr/bin/env python3
"""
KerneTile (KTUI) Widget Documentation Synchronizer
Directly parses KTUI/include/ktui/widgets/*/*_{data,style,logic}.hpp to extract
100% complete event callbacks, fluent properties (with real defaults from *Props),
enum values, AND their inline C++ source comments (`///< ...` / `// ...`),
then updates all dedicated single-widget pages in docs/widgets/.

Usage:
    python scripts/sync_widget_docs.py
"""

from __future__ import annotations

import re
from pathlib import Path
from typing import Dict, List, Optional, Tuple

REPO_ROOT = Path(__file__).resolve().parent.parent
WIDGETS_INC = REPO_ROOT / "KTUI" / "include" / "ktui" / "widgets"
WIDGETS_DOC = REPO_ROOT / "docs" / "widgets"

# Strictly one widget per page (child item helpers like *Item/*Node/*Column stay with parent)
DOC_MAP: Dict[str, Tuple[str, List[str]]] = {
    # Layout (17)
    "layout/vstack.md": ("vstack", ["VStack"]),
    "layout/hstack.md": ("hstack", ["HStack"]),
    "layout/box.md": ("box", ["Box"]),
    "layout/grid.md": ("grid", ["Grid", "GridItem"]),
    "layout/responsive-grid.md": ("grid", ["ResponsiveGrid", "GridItem"]),
    "layout/wrap.md": ("wrap", ["Wrap"]),
    "layout/zstack.md": ("zstack", ["ZStack", "Positioned"]),
    "layout/scroll-view.md": ("scroll_view", ["ScrollView"]),
    "layout/split-view.md": ("split_view", ["SplitView"]),
    "layout/expanded.md": ("layout_primitives", ["Expanded"]),
    "layout/flexible.md": ("layout_primitives", ["Flexible"]),
    "layout/spacer.md": ("layout_primitives", ["Spacer"]),
    "layout/padding.md": ("layout_primitives", ["Padding"]),
    "layout/align.md": ("layout_primitives", ["Align", "Center"]),
    "layout/aspect-ratio.md": ("layout_primitives", ["AspectRatio"]),
    "layout/divider.md": ("layout_primitives", ["Divider"]),
    "layout/visibility.md": ("layout_primitives", ["Visibility"]),
    # Input (11)
    "input/button.md": ("button", ["Button"]),
    "input/toggle-button.md": ("button", ["ToggleButton"]),
    "input/dropdown-button.md": ("dropdown_button", ["DropDownButton"]),
    "input/split-button.md": ("dropdown_button", ["SplitButton"]),
    "input/checkbox.md": ("checkbox", ["Checkbox"]),
    "input/toggle-switch.md": ("toggle_switch", ["ToggleSwitch"]),
    "input/radio-button.md": ("radio", ["RadioButton", "RadioGroup"]),
    "input/radio-card.md": ("radio", ["RadioCard", "RadioCardGroup"]),
    "input/combobox.md": ("combobox", ["ComboBox", "ComboBoxItem"]),
    "input/slider.md": ("slider", ["Slider"]),
    "input/segmented-control.md": ("segmented_control", ["SegmentedControl", "SegmentedItem"]),
    # Text (9)
    "text/text.md": ("text", ["Text"]),
    "text/text-block.md": ("text_block", ["TextBlock"]),
    "text/label.md": ("label", ["Label"]),
    "text/textbox.md": ("textbox", ["TextBox"]),
    "text/ghost-textbox.md": ("textbox", ["GhostTextBox"]),
    "text/password-box.md": ("password_box", ["PasswordBox"]),
    "text/text-area.md": ("text_area", ["TextArea"]),
    "text/auto-suggest-box.md": ("auto_suggest_box", ["AutoSuggestBox"]),
    "text/number-box.md": ("number_box", ["NumberBox"]),
    # Navigation (4)
    "navigation/navigation-view.md": ("navigation_view", ["NavigationView", "NavigationViewItem"]),
    "navigation/pivot.md": ("pivot", ["Pivot", "PivotItem"]),
    "navigation/tab-view.md": ("tab_view", ["TabView", "TabViewItem"]),
    "navigation/breadcrumb-bar.md": ("breadcrumb_bar", ["BreadcrumbBar", "BreadcrumbItem"]),
    # Menus (4)
    "menus/menu-bar.md": ("menu_bar", ["MenuBar", "MenuBarItem"]),
    "menus/command-bar.md": ("command_bar", ["CommandBar", "CommandBarItem"]),
    "menus/menu-flyout.md": ("menu_flyout", ["MenuFlyout", "MenuFlyoutItem"]),
    "menus/context-menu-area.md": ("menu_flyout", ["ContextMenuArea"]),
    # Collections (6)
    "collections/virtual-list.md": ("virtual_list", ["VirtualList"]),
    "collections/data-grid.md": ("data_grid", ["DataGrid", "DataGridColumn", "DataGridRow"]),
    "collections/tree-view.md": ("tree_view", ["TreeView", "TreeViewNode"]),
    "collections/settings-card.md": ("settings_card", ["SettingsCard"]),
    "collections/settings-expander.md": ("settings_card", ["SettingsExpander"]),
    "collections/expander.md": ("expander", ["Expander"]),
    # Media (5)
    "media/image.md": ("image", ["Image"]),
    "media/svg.md": ("svg", ["Svg"]),
    "media/person-picture.md": ("person_picture", ["PersonPicture"]),
    "media/canvas.md": ("canvas", ["Canvas"]),
    "media/chart.md": ("chart", ["Chart"]),
    # Feedback (7)
    "feedback/content-dialog.md": ("content_dialog", ["ContentDialog"]),
    "feedback/toast.md": ("toast", ["Toast"]),
    "feedback/info-bar.md": ("info_bar", ["InfoBar"]),
    "feedback/info-badge.md": ("info_badge", ["InfoBadge"]),
    "feedback/progress-bar.md": ("progress_bar", ["ProgressBar"]),
    "feedback/progress-ring.md": ("progress_ring", ["ProgressRing"]),
    "feedback/tooltip.md": ("tooltip", ["Tooltip"]),
}

CALLBACK_NAME_RE = re.compile(r"^(on_|.*_builder$|.*_painter$|predictor$)")


def strip_comments(src: str) -> str:
    src = re.sub(r"/\*.*?\*/", "", src, flags=re.S)
    src = re.sub(r"//[^\n]*", "", src)
    return src


def extract_line_comment(raw_line: str) -> str:
    m = re.search(r"///<\s*(.+)$", raw_line)
    if m:
        return m.group(1).strip()
    m2 = re.search(r"//\s*(.+)$", raw_line)
    if m2:
        return m2.group(1).strip()
    return ""


def split_top_level_args(arg_str: str) -> List[str]:
    args: List[str] = []
    cur: List[str] = []
    depth_paren = depth_angle = depth_brace = 0
    for ch in arg_str:
        if ch == "(":
            depth_paren += 1
        elif ch == ")":
            depth_paren -= 1
        elif ch == "<":
            depth_angle += 1
        elif ch == ">":
            if depth_angle > 0:
                depth_angle -= 1
        elif ch == "{":
            depth_brace += 1
        elif ch == "}":
            depth_brace -= 1
        if ch == "," and depth_paren == 0 and depth_angle == 0 and depth_brace == 0:
            args.append("".join(cur).strip())
            cur = []
        else:
            cur.append(ch)
    if cur:
        args.append("".join(cur).strip())
    return args


def extract_class_body(src: str, class_name: str) -> Optional[str]:
    m = re.search(rf"\b(?:class|struct)\s+{re.escape(class_name)}\b[^{{;]*\{{", src)
    if not m:
        return None
    start = m.end()
    depth = 1
    i = start
    while i < len(src) and depth > 0:
        if src[i] == "{":
            depth += 1
        elif src[i] == "}":
            depth -= 1
        i += 1
    return src[start : i - 1]


def extract_props_defaults_and_comments(raw_src: str) -> Tuple[Dict[str, str], Dict[str, str]]:
    """Extract member default values and optional comments from *Props / *Data / *Desc structs."""
    defaults: Dict[str, str] = {}
    comments: Dict[str, str] = {}
    for m in re.finditer(r"\bstruct\s+\w+(?:Props|Data|Desc|Config)\b[^{;]*\{", raw_src):
        start = m.end()
        depth = 1
        i = start
        while i < len(raw_src) and depth > 0:
            if raw_src[i] == "{":
                depth += 1
            elif raw_src[i] == "}":
                depth -= 1
            i += 1
        body = raw_src[start : i - 1]
        for line in body.splitlines():
            cmt = extract_line_comment(line)
            code = re.sub(r"//[^\n]*", "", line).strip()
            if not code or code.startswith("#") or "(" in code.split("{")[0]:
                continue
            m1 = re.search(r"\b([a-zA-Z_]\w*)\s*\{([^;{}]*)\}\s*;", code)
            if m1:
                val = m1.group(2).strip()
                defaults[m1.group(1)] = val if val else "{}"
                if cmt:
                    comments[m1.group(1)] = cmt
                continue
            m2 = re.search(r"\b([a-zA-Z_]\w*)\s*=\s*([^;]+);", code)
            if m2:
                defaults[m2.group(1)] = m2.group(2).strip()
                if cmt:
                    comments[m2.group(1)] = cmt
    return defaults, comments


def extract_fluent_methods(
    raw_src: str,
    class_name: str,
    defaults: Dict[str, str],
    struct_comments: Dict[str, str],
) -> Tuple[List[Tuple[str, str, str, str]], List[Tuple[str, str, str, str]]]:
    """Returns (callbacks, properties) where each item is (method_sig, param_type, default_val, comment)."""
    body = extract_class_body(raw_src, class_name)
    if not body:
        return [], []

    callbacks: List[Tuple[str, str, str, str]] = []
    props: List[Tuple[str, str, str, str]] = []
    seen: set[Tuple[str, str]] = set()

    # 1. Extract KTUI_FLUENT_PROP / KTUI_FLUENT_PROP_NOEXCEPT + trailing line comment
    pos = 0
    macro_re = re.compile(r"KTUI_FLUENT_PROP(?:_NOEXCEPT)?\s*\(")
    while True:
        m = macro_re.search(body, pos)
        if not m:
            break
        start = m.end()
        depth = 1
        i = start
        while i < len(body) and depth > 0:
            if body[i] == "(":
                depth += 1
            elif body[i] == ")":
                depth -= 1
            i += 1
        pos = i
        raw_args = body[start : i - 1]
        # Read rest of the line after ')' to capture trailing ///< comment
        line_end = body.find("\n", i)
        tail = body[i : line_end if line_end != -1 else len(body)]
        cmt = extract_line_comment(tail)

        parts = split_top_level_args(raw_args)
        if len(parts) < 4:
            continue
        cls, member_expr, method_name = parts[0], parts[1], parts[2]
        param_type = ", ".join(parts[3:])
        if cls != class_name:
            continue
        field_name = member_expr.split(".")[-1].strip()
        default_val = defaults.get(field_name, "—")
        if not cmt:
            cmt = struct_comments.get(field_name, "—")
        key = (method_name, param_type)
        if key in seen:
            continue
        seen.add(key)

        is_cb = ("Fn<" in param_type) or (
            method_name != "on_content" and bool(CALLBACK_NAME_RE.match(method_name))
        )
        entry = (f"`.{method_name}(...)`", f"`{param_type}`", format_default(default_val), cmt)
        if is_cb:
            callbacks.append(entry)
        else:
            props.append(entry)

    # 2. Extract explicit fluent methods: ClassName& method(params) & ... ///< comment
    explicit_re = re.compile(
        rf"(?:template\s*<[^>]+>\s*(?:requires\s+[^{{;]+?)?)?"
        rf"\b{re.escape(class_name)}\s*&\s+([a-zA-Z_]\w*)\s*\(([^)]*)\)\s*&(?!&)[^\n]*",
        re.S,
    )
    for m in explicit_re.finditer(body):
        method_name = m.group(1)
        raw_params = " ".join(m.group(2).split())
        if method_name in ("operator", "finalize_widget"):
            continue
        full_line = m.group(0)
        cmt = extract_line_comment(full_line) or struct_comments.get(method_name, "—")
        param_desc = raw_params if raw_params else "template <ConcreteStyle>"
        key = (method_name, param_desc)
        if key in seen:
            continue
        seen.add(key)
        is_cb = ("Fn<" in param_desc) or (
            method_name != "on_content" and bool(CALLBACK_NAME_RE.match(method_name))
        )
        sig = f"`.{method_name}<T>()`" if not raw_params and method_name == "style" else f"`.{method_name}({param_desc})`"
        entry = (sig, f"`{param_desc}`", "—", cmt)
        if is_cb:
            callbacks.append(entry)
        else:
            props.append(entry)

    return callbacks, props


def extract_enums(raw_src: str) -> List[Tuple[str, List[str]]]:
    enums: List[Tuple[str, List[str]]] = []
    seen = set()
    clean_src = strip_comments(raw_src)
    for m in re.finditer(r"\benum\s+class\s+([A-Za-z_]\w*)\s*(?::\s*[\w:]+\s*)?\{([^}]*)\}", clean_src, re.S):
        ename = m.group(1)
        if ename in seen or ename == "Kind":
            continue
        seen.add(ename)
        vals = []
        for raw in m.group(2).split(","):
            tok = raw.strip().split("=")[0].strip()
            if tok and re.match(r"^[A-Za-z_]\w*$", tok):
                vals.append(tok)
        if vals:
            enums.append((ename, vals))
    return enums


def format_default(val: str) -> str:
    if not val or val == "—":
        return "—"
    val = " ".join(val.split())
    if len(val) > 36:
        val = val[:33] + "..."
    val = val.replace("|", "\\|")
    return f"`{val}`"


def escape_md(text: str) -> str:
    return text.replace("|", "\\|")


def escape_prose(text: str) -> str:
    return text.replace("|", "\\|").replace("<", "&lt;").replace(">", "&gt;")


def build_api_block(folder: str, classes: List[str]) -> str:
    fdir = WIDGETS_INC / folder
    combined_raw = ""
    if fdir.exists():
        for hpp in sorted(fdir.glob("*.hpp")):
            combined_raw += "\n" + hpp.read_text(encoding="utf-8", errors="ignore")

    defaults, struct_comments = extract_props_defaults_and_comments(combined_raw)
    enums = extract_enums(combined_raw)

    lines: List[str] = ["<!-- @ktui-auto-api-start -->"]

    per_class_cbs: List[Tuple[str, List[Tuple[str, str, str, str]]]] = []
    per_class_props: List[Tuple[str, List[Tuple[str, str, str, str]]]] = []

    for cls in classes:
        cbs, props = extract_fluent_methods(combined_raw, cls, defaults, struct_comments)
        if cbs:
            per_class_cbs.append((cls, cbs))
        if props:
            per_class_props.append((cls, props))

    multi_cls = len(classes) > 1

    # Section 1: Event Callbacks (grouped by ### ClassName if >1 class, no redundant column)
    lines.append("## 事件回调参考\n")
    if per_class_cbs:
        for cls, cbs in per_class_cbs:
            if multi_cls:
                lines.append(f"### `{cls}`\n")
            lines.append("| 回调方法 | 签名类型 | 说明 |")
            lines.append("| :--- | :--- | :--- |")
            for sig, ptype, _, cmt in cbs:
                lines.append(f"| {escape_md(sig)} | {escape_md(ptype)} | {escape_prose(cmt)} |")
            lines.append("")
    else:
        lines.append("本控件无独立交互事件回调。\n")

    # Section 2: Fluent Properties (grouped by ### ClassName if >1 class, no redundant column)
    lines.append("## 完整链式属性参考\n")
    if per_class_props:
        for cls, props in per_class_props:
            if multi_cls:
                lines.append(f"### `{cls}`\n")
            lines.append("| 属性方法 | 参数类型 | 默认值 | 说明 |")
            lines.append("| :--- | :--- | :--- | :--- |")
            for sig, ptype, dval, cmt in props:
                lines.append(f"| {escape_md(sig)} | {escape_md(ptype)} | {dval} | {escape_prose(cmt)} |")
            lines.append("")

    # Section 3: Associated Enums
    if enums:
        lines.append("## 关联枚举类型\n")
        lines.append("| 枚举类型 | 可选取值 |")
        lines.append("| :--- | :--- |")
        for ename, vals in enums:
            val_str = " / ".join(f"`{v}`" for v in vals)
            lines.append(f"| `{ename}` | {val_str} |")
        lines.append("")

    lines.append("<!-- @ktui-auto-api-end -->")
    return "\n".join(lines)


def sync_doc(doc_rel: str, folder: str, classes: List[str]) -> None:
    doc_path = WIDGETS_DOC / doc_rel
    if not doc_path.exists():
        print(f"[SKIP] Missing doc: {doc_rel}")
        return

    content = doc_path.read_text(encoding="utf-8")
    api_block = build_api_block(folder, classes)

    marker_re = re.compile(r"<!-- @ktui-auto-api-start -->.*?<!-- @ktui-auto-api-end -->", re.S)
    if marker_re.search(content):
        new_content = marker_re.sub(api_block, content, count=1)
    else:
        insert_before = re.search(r"\n## 可插拔样式|\n## 交互与注意事项|\n<RelatedLinks", content)
        if insert_before:
            idx = insert_before.start()
            new_content = content[:idx] + "\n" + api_block + "\n" + content[idx:]
        else:
            new_content = content.rstrip() + "\n\n" + api_block + "\n"

    doc_path.write_text(new_content, encoding="utf-8")


def main() -> None:
    for doc_rel, (folder, classes) in DOC_MAP.items():
        sync_doc(doc_rel, folder, classes)
    print(f"Synced {len(DOC_MAP)} single-widget documentation pages with source comments.")


if __name__ == "__main__":
    main()
