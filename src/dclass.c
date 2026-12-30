/* AESBuilder: the form designer's components (dclass.h).
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "dclass.h"
#include "xfm.h"
#include "axcode.h"

/* setters whose AESXCL calls take another shape */
static void set_password_char(AxControl *c, int v) { ax_set_password_char(c, (uint32_t)v); }
static void set_lines(AxControl *c, const char *s) { ax_set_text(c, s); }
static void set_bevel_style(AxControl *c, int v) { ax_set_bevel_style(c, v); }

static void set_radio_items(AxControl *c, const char *s)       /* (a TRadioGroup's: buttons in a group box) */
{
    AxValue v = { AXV_STR, 0, 0, s };
    ax_member_set(c, "Items", NULL, 0, &v);
}

#define P_END { NULL, 0, NULL, NULL, NULL, NULL, NULL, 0 }

/* the VCL's colour names (Delphi's TColor constants), the Inspector's list */
#define COLORS "clBlack clMaroon clGreen clOlive clNavy clPurple clTeal clGray clSilver clRed clLime clYellow clBlue " \
    "clFuchsia clAqua clWhite clMoneyGreen clSkyBlue clCream clMedGray clScrollBar clBackground clActiveCaption " \
    "clInactiveCaption clMenu clWindow clWindowFrame clMenuText clWindowText clCaptionText clHighlight " \
    "clHighlightText clBtnFace clBtnShadow clGrayText clBtnText clBtnHighlight clInfoText clInfoBk"

/* Font and Color (A6b), set by name through AESXCL's members: a control's, then a form's */
#define FONT_PROPS(color_def) \
    { "Color", PT_COLOR, COLORS, color_def, NULL, NULL, NULL, 1 }, \
    { "Font.Color", PT_COLOR, COLORS, "clWindowText", NULL, NULL, NULL, 1 }, \
    { "Font.Height", PT_INT, NULL, "", NULL, NULL, NULL, 1 }, \
    { "Font.Name", PT_STR, NULL, "", NULL, NULL, NULL, 1 }, \
    { "Font.Size", PT_INT, NULL, "", NULL, NULL, NULL, 1 }, \
    { "Font.Style", PT_SET, "fsBold fsItalic fsUnderline fsStrikeOut", "[]", NULL, NULL, NULL, 1 }

const PropDef dc_common[] = {
    FONT_PROPS(""),
    { "ParentColor", PT_BOOL, NULL, "False", NULL, NULL, NULL, 1 },
    { "ParentFont", PT_BOOL, NULL, "True", NULL, NULL, NULL, 1 },
    { "Left", PT_INT, NULL, "", NULL, NULL },
    { "Top", PT_INT, NULL, "", NULL, NULL },
    { "Width", PT_INT, NULL, "", NULL, NULL },
    { "Height", PT_INT, NULL, "", NULL, NULL },
    { "Align", PT_ENUM, "alNone alTop alBottom alLeft alRight alClient", "alNone", ax_set_align, NULL },
    { "Anchors", PT_SET, "akLeft akTop akRight akBottom", "[akLeft, akTop]", ax_set_anchors, NULL },
    { "Enabled", PT_BOOL, NULL, "True", ax_set_enabled, NULL },
    { "Visible", PT_BOOL, NULL, "True", NULL, NULL, "ax_set_visible" },          /* (shown in the designer all the same) */
    { "Hint", PT_STR, NULL, "", NULL, NULL },
    { "Tag", PT_INT, NULL, "0", NULL, NULL, "ax_set_tag" },
    P_END
};

const PropDef dc_focus[] = {
    { "TabOrder", PT_INT, NULL, "", NULL, NULL, "ax_set_tab_order" },
    { "TabStop", PT_BOOL, NULL, "True", NULL, NULL, "ax_set_tab_stop" },
    P_END
};

const PropDef dc_form[] = {
    FONT_PROPS("clBtnFace"),
    { "Left", PT_INT, NULL, "0", NULL, NULL, "ax_set_left" },
    { "Top", PT_INT, NULL, "0", NULL, NULL, "ax_set_top" },
    { "Caption", PT_STR, NULL, "", NULL, NULL, "ax_set_caption" },
    { "ClientWidth", PT_INT, NULL, "", NULL, NULL },
    { "ClientHeight", PT_INT, NULL, "", NULL, NULL },
    { "Position", PT_ENUM, "poDesigned poDefault poDefaultPosOnly poDefaultSizeOnly poScreenCenter poDesktopCenter "
                           "poMainFormCenter poOwnerFormCenter", "poDefaultPosOnly", NULL, NULL, "ax_set_form_position" },
    { "BorderStyle", PT_ENUM, "bsNone bsSingle bsSizeable bsDialog bsToolWindow bsSizeToolWin", "bsSizeable", NULL,
      NULL, "ax_set_border_style" },
    { "KeyPreview", PT_BOOL, NULL, "False", NULL, NULL, "ax_set_key_preview" },
    { "Hint", PT_STR, NULL, "", NULL, NULL },
    { "Tag", PT_INT, NULL, "0", NULL, NULL, "ax_set_tag" },
    P_END
};

static const PropDef p_label[] = {
    { "Caption", PT_STR, NULL, "", NULL, ax_set_caption },
    { "Alignment", PT_ENUM, "taLeftJustify taRightJustify taCenter", "taLeftJustify", ax_set_alignment, NULL },
    { "AutoSize", PT_BOOL, NULL, "True", ax_set_auto_size, NULL },
    { "WordWrap", PT_BOOL, NULL, "False", NULL, NULL, NULL, 1 },
    P_END
};
static const PropDef p_button[] = {
    { "Caption", PT_STR, NULL, "", NULL, ax_set_caption },
    { "Default", PT_BOOL, NULL, "False", NULL, NULL, "ax_set_default" },         /* (not the IDE's own default button) */
    { "Cancel", PT_BOOL, NULL, "False", NULL, NULL, "ax_set_cancel" },
    { "ModalResult", PT_ENUM, "mrNone mrOk mrCancel mrAbort mrRetry mrIgnore mrYes mrNo mrClose", "mrNone", NULL, NULL, "ax_set_modal_result" },
    P_END
};
static const PropDef p_edit[] = {
    { "Text", PT_STR, NULL, "", NULL, ax_set_text },
    { "ReadOnly", PT_BOOL, NULL, "False", ax_set_read_only, NULL },
    { "MaxLength", PT_INT, NULL, "0", ax_set_max_length, NULL },
    { "PasswordChar", PT_CHAR, NULL, "#0", set_password_char, NULL, "ax_set_password_char" },
    { "Alignment", PT_ENUM, "taLeftJustify taRightJustify taCenter", "taLeftJustify", ax_set_alignment, NULL },
    { "TextHint", PT_STR, NULL, "", NULL, NULL, NULL, 1 },
    P_END
};
static const PropDef p_check[] = {
    { "Caption", PT_STR, NULL, "", NULL, ax_set_caption },
    { "Checked", PT_BOOL, NULL, "False", ax_set_checked, NULL },
    { "AllowGrayed", PT_BOOL, NULL, "False", ax_set_allow_grayed, NULL },
    { "State", PT_ENUM, "cbUnchecked cbChecked cbGrayed", "cbUnchecked", ax_set_state, NULL },
    P_END
};
static const PropDef p_radio[] = {
    { "Caption", PT_STR, NULL, "", NULL, ax_set_caption },
    { "Checked", PT_BOOL, NULL, "False", ax_set_checked, NULL },
    P_END
};
static const PropDef p_panel[] = {
    { "Caption", PT_STR, NULL, "", NULL, ax_set_caption },
    { "Alignment", PT_ENUM, "taLeftJustify taRightJustify taCenter", "taCenter", ax_set_alignment, NULL },
    { "BevelOuter", PT_ENUM, "bvNone bvLowered bvRaised bvSpace", "bvRaised", ax_set_bevel_outer, NULL },
    P_END
};
static const PropDef p_caption[] = {
    { "Caption", PT_STR, NULL, "", NULL, ax_set_caption },
    P_END
};
static const PropDef p_listbox[] = {
    { "Items.Strings", PT_STRINGS, NULL, "", NULL, ax_set_items_text },
    { "ItemIndex", PT_INT, NULL, "-1", ax_set_item_index, NULL },
    { "Sorted", PT_BOOL, NULL, "False", ax_set_sorted, NULL },
    { "MultiSelect", PT_BOOL, NULL, "False", ax_set_multi_select, NULL },
    P_END
};
static const PropDef p_checklist[] = {
    { "Items.Strings", PT_STRINGS, NULL, "", NULL, ax_set_items_text },
    { "Sorted", PT_BOOL, NULL, "False", ax_set_sorted, NULL },
    P_END
};
static const PropDef p_combo[] = {
    { "Style", PT_ENUM, "csDropDown csSimple csDropDownList", "csDropDown", ax_set_style, NULL },
    { "Items.Strings", PT_STRINGS, NULL, "", NULL, ax_set_items_text },
    { "ItemIndex", PT_INT, NULL, "-1", ax_set_item_index, NULL },
    { "Text", PT_STR, NULL, "", NULL, ax_set_text },
    { "Sorted", PT_BOOL, NULL, "False", ax_set_sorted, NULL },
    { "DropDownCount", PT_INT, NULL, "8", ax_set_drop_down_count, NULL },
    { "TextHint", PT_STR, NULL, "", NULL, NULL, NULL, 1 },
    P_END
};
static const PropDef p_memo[] = {
    { "Lines.Strings", PT_STRINGS, NULL, "", NULL, set_lines, "ax_set_text" },
    { "ReadOnly", PT_BOOL, NULL, "False", ax_set_read_only, NULL },
    { "MaxLength", PT_INT, NULL, "0", ax_set_max_length, NULL },
    { "ScrollBars", PT_ENUM, "ssNone ssHorizontal ssVertical ssBoth", "ssNone", ax_set_scroll_bars, NULL },
    { "WantReturns", PT_BOOL, NULL, "True", ax_set_want_returns, NULL },
    { "WantTabs", PT_BOOL, NULL, "False", ax_set_want_tabs, NULL },
    { "TextHint", PT_STR, NULL, "", NULL, NULL, NULL, 1 },
    P_END
};
static const PropDef p_scrollbar[] = {
    { "Kind", PT_ENUM, "sbHorizontal sbVertical", "sbHorizontal", ax_set_sb_kind, NULL },
    { "Min", PT_INT, NULL, "0", ax_set_min, NULL },
    { "Max", PT_INT, NULL, "100", ax_set_max, NULL },
    { "Position", PT_INT, NULL, "0", ax_set_position, NULL },
    { "PageSize", PT_INT, NULL, "0", ax_set_page_size, NULL },
    { "SmallChange", PT_INT, NULL, "1", ax_set_small_change, NULL },
    { "LargeChange", PT_INT, NULL, "1", ax_set_large_change, NULL },
    P_END
};
static const PropDef p_trackbar[] = {
    { "Orientation", PT_ENUM, "trHorizontal trVertical", "trHorizontal", ax_set_orientation, NULL },
    { "Min", PT_INT, NULL, "0", ax_set_min, NULL },
    { "Max", PT_INT, NULL, "10", ax_set_max, NULL },
    { "Position", PT_INT, NULL, "0", ax_set_position, NULL },
    { "Frequency", PT_INT, NULL, "1", ax_set_frequency, NULL },
    P_END
};
static const PropDef p_progress[] = {
    { "Orientation", PT_ENUM, "pbHorizontal pbVertical", "pbHorizontal", ax_set_orientation, NULL },
    { "Min", PT_INT, NULL, "0", ax_set_min, NULL },
    { "Max", PT_INT, NULL, "100", ax_set_max, NULL },
    { "Position", PT_INT, NULL, "0", ax_set_position, NULL },
    { "Step", PT_INT, NULL, "10", ax_set_step, NULL },
    P_END
};
static const PropDef p_updown[] = {
    { "Orientation", PT_ENUM, "udHorizontal udVertical", "udVertical", ax_set_orientation, NULL },
    { "Min", PT_INT, NULL, "0", ax_set_min, NULL },
    { "Max", PT_INT, NULL, "100", ax_set_max, NULL },
    { "Position", PT_INT, NULL, "0", ax_set_position, NULL },
    { "Increment", PT_INT, NULL, "1", ax_set_increment, NULL },
    { "Wrap", PT_BOOL, NULL, "False", ax_set_wrap, NULL },
    P_END
};
static const PropDef p_bevel[] = {
    { "Shape", PT_ENUM, "bsBox bsFrame bsTopLine bsBottomLine bsLeftLine bsRightLine bsSpacer", "bsBox", ax_set_shape,
      NULL },
    { "Style", PT_ENUM, "- bsLowered bsRaised", "bsLowered", set_bevel_style, NULL, "ax_set_bevel_style" },
    P_END
};
static const PropDef p_status[] = {
    { "SimplePanel", PT_BOOL, NULL, "False", ax_set_simple_panel, NULL },
    { "SimpleText", PT_STR, NULL, "", NULL, ax_set_simple_text },
    P_END
};
static const PropDef p_grid[] = {
    { "ColCount", PT_INT, NULL, "5", ax_set_col_count, NULL },
    { "RowCount", PT_INT, NULL, "5", ax_set_row_count, NULL },
    { "FixedCols", PT_INT, NULL, "1", ax_set_fixed_cols, NULL },
    { "FixedRows", PT_INT, NULL, "1", ax_set_fixed_rows, NULL },
    { "DefaultColWidth", PT_INT, NULL, "64", ax_set_default_col_width, NULL },
    { "DefaultRowHeight", PT_INT, NULL, "24", ax_set_default_row_height, NULL },
    P_END
};
static const PropDef p_timer[] = {
    { "Enabled", PT_BOOL, NULL, "True", NULL, NULL, "ax_set_enabled" },
    { "Interval", PT_INT, NULL, "1000", NULL, NULL, "ax_set_interval" },
    { "Tag", PT_INT, NULL, "0", NULL, NULL, "ax_set_tag" },
    P_END
};
static const PropDef p_filedlg[] = {
    { "DefaultExt", PT_STR, NULL, "", NULL, NULL, "ax_set_default_ext" },
    { "FileName", PT_STR, NULL, "", NULL, NULL, "ax_set_file_name" },
    { "Filter", PT_STR, NULL, "", NULL, NULL, "ax_set_filter" },
    { "FilterIndex", PT_INT, NULL, "1", NULL, NULL, "ax_set_filter_index" },
    { "InitialDir", PT_STR, NULL, "", NULL, NULL, "ax_set_initial_dir" },
    { "Title", PT_STR, NULL, "", NULL, NULL, "ax_set_title" },
    { "Tag", PT_INT, NULL, "0", NULL, NULL, "ax_set_tag" },
    P_END
};
static const PropDef p_component[] = {
    { "Tag", PT_INT, NULL, "0", NULL, NULL, "ax_set_tag" },
    P_END
};
static const PropDef p_none[] = { P_END };
/* TLine (VB6's Line): its ends, BorderStyle VB6's (0 none, 1 solid, 2 dashes, 3 dots, 4 dash dot, 5 dash dot dot) */
static const PropDef p_line[] = {
    { "X1", PT_INT, NULL, "", NULL, NULL, NULL, 1 },
    { "Y1", PT_INT, NULL, "", NULL, NULL, NULL, 1 },
    { "X2", PT_INT, NULL, "", NULL, NULL, NULL, 1 },
    { "Y2", PT_INT, NULL, "", NULL, NULL, NULL, 1 },
    { "Pen.Color", PT_COLOR, COLORS, "clBlack", NULL, NULL, NULL, 1 },
    { "Pen.Width", PT_INT, NULL, "1", NULL, NULL, NULL, 1 },
    { "BorderStyle", PT_INT, NULL, "1", NULL, NULL, NULL, 1 },
    { "Visible", PT_BOOL, NULL, "True", NULL, NULL, "ax_set_visible" },
    { "Tag", PT_INT, NULL, "0", NULL, NULL, "ax_set_tag" },
    P_END
};

/* ---- gxPascal's units' classes: AESXCL has the component they come from, Pascal the rest ---- */

#define ALIGNMENT { "Alignment", PT_ENUM, "taLeftJustify taRightJustify taCenter", "taLeftJustify", ax_set_alignment, NULL }
#define READONLY { "ReadOnly", PT_BOOL, NULL, "False", NULL, NULL }

static const PropDef p_printdlg[] = {
    { "Collate", PT_BOOL, NULL, "False", NULL, NULL },
    { "Copies", PT_INT, NULL, "1", NULL, NULL },
    { "FromPage", PT_INT, NULL, "0", NULL, NULL },
    { "ToPage", PT_INT, NULL, "0", NULL, NULL },
    { "MinPage", PT_INT, NULL, "0", NULL, NULL },
    { "MaxPage", PT_INT, NULL, "0", NULL, NULL },
    { "Options", PT_SET, "poPrintToFile poPageNums poSelection poWarning poHelp poDisablePrintToFile", "[]", NULL, NULL },
    { "PrintRange", PT_ENUM, "prAllPages prSelection prPageNums", "prAllPages", NULL, NULL },
    { "PrintToFile", PT_BOOL, NULL, "False", NULL, NULL },
    { "Tag", PT_INT, NULL, "0", NULL, NULL },
    P_END
};
static const PropDef p_spin[] = {
    { "Value", PT_INT, NULL, "0", NULL, NULL },
    { "MinValue", PT_INT, NULL, "0", NULL, NULL },
    { "MaxValue", PT_INT, NULL, "0", NULL, NULL },
    { "Increment", PT_INT, NULL, "1", NULL, NULL },
    { "EditorEnabled", PT_BOOL, NULL, "True", NULL, NULL },
    { "ReadOnly", PT_BOOL, NULL, "False", ax_set_read_only, NULL },
    { "MaxLength", PT_INT, NULL, "0", ax_set_max_length, NULL },
    ALIGNMENT,
    P_END
};
#define EDIT_BUTTON(side) \
    { side ".DisabledImageIndex", PT_INT, NULL, "-1", NULL, NULL }, \
    { side ".DropDownMenu", PT_REF, "TPopupMenu", "", NULL, NULL }, \
    { side ".Enabled", PT_BOOL, NULL, "True", NULL, NULL }, \
    { side ".Hint", PT_STR, NULL, "", NULL, NULL }, \
    { side ".ImageIndex", PT_INT, NULL, "-1", NULL, NULL }, \
    { side ".Visible", PT_BOOL, NULL, "False", NULL, NULL }
static const PropDef p_buttonedit[] = {
    { "Text", PT_STR, NULL, "", NULL, ax_set_text },
    { "ReadOnly", PT_BOOL, NULL, "False", ax_set_read_only, NULL },
    { "MaxLength", PT_INT, NULL, "0", ax_set_max_length, NULL },
    { "PasswordChar", PT_CHAR, NULL, "#0", set_password_char, NULL, "ax_set_password_char" },
    ALIGNMENT,
    { "TextHint", PT_STR, NULL, "", NULL, NULL, NULL, 1 },
    { "Images", PT_REF, "TImageList", "", NULL, NULL },
    EDIT_BUTTON("LeftButton"),
    EDIT_BUTTON("RightButton"),
    P_END
};
static const PropDef p_linklabel[] = {
    { "Caption", PT_STR, NULL, "", NULL, ax_set_caption },
    { "AutoSize", PT_BOOL, NULL, "True", NULL, NULL },
    P_END
};
static const PropDef p_tray[] = {
    { "Animate", PT_BOOL, NULL, "False", NULL, NULL },
    { "AnimateInterval", PT_INT, NULL, "1000", NULL, NULL },
    { "BalloonFlags", PT_ENUM, "bfNone bfInfo bfWarning bfError", "bfNone", NULL, NULL },
    { "BalloonHint", PT_STR, NULL, "", NULL, NULL },
    { "BalloonTimeout", PT_INT, NULL, "10000", NULL, NULL },
    { "BalloonTitle", PT_STR, NULL, "", NULL, NULL },
    { "Hint", PT_STR, NULL, "", NULL, NULL },
    { "Icon.Data", PT_ICON, NULL, "", NULL, NULL },
    { "IconIndex", PT_INT, NULL, "0", NULL, NULL },
    { "Icons", PT_REF, "TImageList", "", NULL, NULL },
    { "PopupMenu", PT_REF, "TPopupMenu", "", NULL, NULL },
    { "Visible", PT_BOOL, NULL, "False", NULL, NULL },
    { "Tag", PT_INT, NULL, "0", NULL, NULL },
    P_END
};
static const PropDef p_datasource[] = {
    { "AutoEdit", PT_BOOL, NULL, "True", NULL, NULL },
    { "DataSet", PT_REF, "TBufDataset TSQLQuery", "", NULL, NULL },
    { "Enabled", PT_BOOL, NULL, "True", NULL, NULL },
    { "Tag", PT_INT, NULL, "0", NULL, NULL },
    P_END
};
/* (a field's name is typed: the designer opens no dataset) */
#define FIELD \
    { "DataField", PT_STR, NULL, "", NULL, NULL }, \
    { "DataSource", PT_REF, "TDataSource", "", NULL, NULL }
#define LOOKUP \
    { "KeyField", PT_STR, NULL, "", NULL, NULL }, \
    { "ListField", PT_STR, NULL, "", NULL, NULL }, \
    { "ListSource", PT_REF, "TDataSource", "", NULL, NULL }
static const PropDef p_dbedit[] = {
    FIELD, READONLY,
    { "MaxLength", PT_INT, NULL, "0", ax_set_max_length, NULL },
    { "PasswordChar", PT_CHAR, NULL, "#0", set_password_char, NULL, "ax_set_password_char" },
    ALIGNMENT,
    { "TextHint", PT_STR, NULL, "", NULL, NULL, NULL, 1 },
    P_END
};
static const PropDef p_dbtext[] = {
    FIELD, ALIGNMENT,
    { "AutoSize", PT_BOOL, NULL, "True", ax_set_auto_size, NULL },
    { "WordWrap", PT_BOOL, NULL, "False", NULL, NULL, NULL, 1 },
    P_END
};
static const PropDef p_dbmemo[] = {
    FIELD, READONLY,
    { "AutoDisplay", PT_BOOL, NULL, "True", NULL, NULL },
    { "MaxLength", PT_INT, NULL, "0", ax_set_max_length, NULL },
    { "ScrollBars", PT_ENUM, "ssNone ssHorizontal ssVertical ssBoth", "ssNone", ax_set_scroll_bars, NULL },
    { "WantReturns", PT_BOOL, NULL, "True", ax_set_want_returns, NULL },
    { "WantTabs", PT_BOOL, NULL, "False", ax_set_want_tabs, NULL },
    P_END
};
static const PropDef p_dbcheck[] = {
    FIELD, READONLY,
    { "Caption", PT_STR, NULL, "", NULL, ax_set_caption },
    { "AllowGrayed", PT_BOOL, NULL, "False", ax_set_allow_grayed, NULL },
    { "ValueChecked", PT_STR, NULL, "'True'", NULL, NULL },
    { "ValueUnchecked", PT_STR, NULL, "'False'", NULL, NULL },
    P_END
};
static const PropDef p_dbradio[] = {
    FIELD, READONLY,
    { "Caption", PT_STR, NULL, "", NULL, ax_set_caption },
    { "Columns", PT_INT, NULL, "1", NULL, NULL, NULL, 1 },
    { "Items.Strings", PT_STRINGS, NULL, "", NULL, set_radio_items, "ax_set_items_text" },
    { "Values.Strings", PT_STRINGS, NULL, "", NULL, NULL },
    P_END
};
static const PropDef p_dblist[] = {
    FIELD, READONLY,
    { "Items.Strings", PT_STRINGS, NULL, "", NULL, ax_set_items_text },
    P_END
};
static const PropDef p_dbcombo[] = {
    FIELD, READONLY,
    { "Style", PT_ENUM, "csDropDown csSimple csDropDownList", "csDropDown", ax_set_style, NULL },
    { "Items.Strings", PT_STRINGS, NULL, "", NULL, ax_set_items_text },
    { "Sorted", PT_BOOL, NULL, "False", ax_set_sorted, NULL },
    { "DropDownCount", PT_INT, NULL, "8", ax_set_drop_down_count, NULL },
    P_END
};
static const PropDef p_dblookup[] = { FIELD, LOOKUP, READONLY, P_END };
static const PropDef p_dbimage[] = {
    FIELD, READONLY,
    { "AutoDisplay", PT_BOOL, NULL, "True", NULL, NULL },
    { "Stretch", PT_BOOL, NULL, "False", NULL, NULL, NULL, 1 },
    P_END
};
#define NAV_BUTTONS "nbFirst nbPrior nbNext nbLast nbInsert nbDelete nbEdit nbPost nbCancel nbRefresh"
static const PropDef p_dbnav[] = {
    { "DataSource", PT_REF, "TDataSource", "", NULL, NULL },
    { "ConfirmDelete", PT_BOOL, NULL, "True", NULL, NULL },
    { "VisibleButtons", PT_SET, NAV_BUTTONS,
      "[nbFirst, nbPrior, nbNext, nbLast, nbInsert, nbDelete, nbEdit, nbPost, nbCancel, nbRefresh]", NULL, NULL },
    P_END
};
static const PropDef p_dbgrid[] = {
    { "DataSource", PT_REF, "TDataSource", "", NULL, NULL },
    READONLY,
    { "DefaultDrawing", PT_BOOL, NULL, "True", NULL, NULL },
    { "Options", PT_SET, "dgEditing dgAlwaysShowEditor dgTitles dgIndicator dgColumnResize dgColLines dgRowLines dgTabs "
                         "dgRowSelect dgAlwaysShowSelection dgConfirmDelete dgCancelOnExit dgMultiSelect dgTitleClick "
                         "dgTitleHotTrack",
      "[dgEditing, dgTitles, dgIndicator, dgColumnResize, dgColLines, dgRowLines, dgTabs, dgConfirmDelete, "
      "dgCancelOnExit, dgTitleClick, dgTitleHotTrack]", NULL, NULL },
    P_END
};

#define CLICKS "OnClick OnDblClick"
#define FOCUS_EV "OnEnter OnExit OnKeyDown OnKeyPress"

const ClassDef dc_classes[] = {
    { "TForm", 0, NULL, 400, 300, 1, 0, 0, "Caption", dc_form,
      "OnCreate OnDestroy OnShow OnHide OnClose OnCloseQuery OnResize OnKeyDown OnKeyPress" },
    { "TLabel", AX_LABEL, "Standard", 65, 15, 0, 0, 0, "Caption", p_label, CLICKS },
    { "TButton", AX_BUTTON, "Standard", 75, 25, 0, 0, 1, "Caption", p_button, "OnClick " FOCUS_EV },
    { "TEdit", AX_EDIT, "Standard", 121, 23, 0, 0, 1, "Text", p_edit, "OnChange OnClick OnDblClick " FOCUS_EV },
    { "TMemo", AX_MEMO, "Standard", 185, 89, 0, 0, 1, NULL, p_memo, "OnChange OnClick OnDblClick " FOCUS_EV },
    { "TCheckBox", AX_CHECKBOX, "Standard", 97, 17, 0, 0, 1, "Caption", p_check, "OnClick " FOCUS_EV },
    { "TRadioButton", AX_RADIOBUTTON, "Standard", 113, 17, 0, 0, 1, "Caption", p_radio, "OnClick " FOCUS_EV },
    { "TListBox", AX_LISTBOX, "Standard", 121, 97, 0, 0, 1, NULL, p_listbox, CLICKS " " FOCUS_EV },
    { "TComboBox", AX_COMBOBOX, "Standard", 145, 23, 0, 0, 1, "Text", p_combo,
      "OnChange OnSelect OnDropDown OnCloseUp " FOCUS_EV },
    { "TScrollBar", AX_SCROLLBAR, "Standard", 121, 17, 0, 0, 1, NULL, p_scrollbar, "OnChange OnScroll " FOCUS_EV },
    { "TGroupBox", AX_GROUPBOX, "Standard", 185, 105, 1, 0, 0, "Caption", p_caption, CLICKS },
    { "TPanel", AX_PANEL, "Standard", 185, 41, 1, 0, 0, "Caption", p_panel, CLICKS " OnResize" },
    { "TMainMenu", AX_MAINMENU, "Standard", 0, 0, 0, 1, 0, NULL, p_component, "" },
    { "TPopupMenu", AX_POPUPMENU, "Standard", 0, 0, 0, 1, 0, NULL, p_component, "OnPopup" },
    { "TCheckListBox", AX_CHECKLISTBOX, "Additional", 121, 97, 0, 0, 1, NULL, p_checklist,
      CLICKS " OnClickCheck " FOCUS_EV },
    { "TBevel", AX_BEVEL, "Additional", 50, 50, 0, 0, 0, NULL, p_bevel, "" },
    { "TLine", AX_SHAPE, "Additional", 96, 0, 0, 0, 0, NULL, p_line, "", 1 },
    { "TSplitter", AX_SPLITTER, "Additional", 3, 100, 0, 0, 0, NULL, p_none, "OnMoved" },
    { "TStringGrid", AX_STRINGGRID, "Additional", 320, 120, 0, 0, 1, NULL, p_grid, CLICKS " " FOCUS_EV },
    { "TPaintBox", AX_PAINTBOX, "System", 105, 105, 0, 0, 0, NULL, p_none,
      CLICKS " OnPaint OnMouseDown OnMouseMove OnMouseUp" },
    { "TTimer", AX_TIMER, "System", 0, 0, 0, 1, 0, NULL, p_timer, "OnTimer" },
    { "TTrackBar", AX_TRACKBAR, "Win32", 150, 45, 0, 0, 1, NULL, p_trackbar, "OnChange " FOCUS_EV },
    { "TProgressBar", AX_PROGRESSBAR, "Win32", 150, 17, 0, 0, 0, NULL, p_progress, "" },
    { "TUpDown", AX_UPDOWN, "Win32", 17, 23, 0, 0, 1, NULL, p_updown, "OnChange OnClick" },
    { "TPageControl", AX_PAGECONTROL, "Win32", 289, 193, 1, 0, 1, NULL, p_none, "OnChange " FOCUS_EV },
    { "TTabSheet", AX_TABSHEET, NULL, 0, 0, 1, 0, 0, "Caption", p_caption, "OnShow OnHide" },
    { "TStatusBar", AX_STATUSBAR, "Win32", 0, 19, 0, 0, 0, NULL, p_status, CLICKS },
    { "TTreeView", AX_TREEVIEW, "Win32", 121, 97, 0, 0, 1, NULL, p_none,
      "OnChange OnClick OnDblClick OnExpanded OnCollapsed " FOCUS_EV },
    { "TListView", AX_LISTVIEW, "Win32", 250, 150, 0, 0, 1, NULL, p_none,
      "OnChange OnClick OnDblClick OnColumnClick " FOCUS_EV },
    { "TOpenDialog", AX_OPENDIALOG, "Dialogs", 0, 0, 0, 1, 0, NULL, p_filedlg, "" },
    { "TSaveDialog", AX_SAVEDIALOG, "Dialogs", 0, 0, 0, 1, 0, NULL, p_filedlg, "" },
    { "TCodeEdit", AX_CODEEDIT, "AESXCL", 320, 200, 0, 0, 1, NULL, p_none, "OnChange OnStatusChange " FOCUS_EV },
    /* gxPascal's units' */
    { "TButtonedEdit", AX_EDIT, "Additional", 121, 23, 0, 0, 1, "Text", p_buttonedit,
      "OnChange OnRightButtonClick OnLeftButtonClick OnClick OnDblClick " FOCUS_EV, 0, 1 },
    { "TSearchBox", AX_EDIT, "Additional", 121, 23, 0, 0, 1, "Text", p_edit,
      "OnInvokeSearch OnChange OnClick OnDblClick " FOCUS_EV, 0, 1 },
    { "TSpinEdit", AX_EDIT, "Additional", 121, 23, 0, 0, 1, NULL, p_spin, "OnChange OnClick OnDblClick " FOCUS_EV, 0, 1 },
    { "TLinkLabel", AX_PANEL, "Additional", 80, 17, 0, 0, 0, "Caption", p_linklabel, "OnLinkClick", 0, 1 },
    { "TTrayIcon", 0, "Additional", 0, 0, 0, 1, 0, NULL, p_tray,
      "OnClick OnDblClick OnMouseDown OnMouseMove OnMouseUp OnBalloonClick OnAnimate", 0, 1 },
    { "TOpenPictureDialog", AX_OPENDIALOG, "Dialogs", 0, 0, 0, 1, 0, NULL, p_filedlg, "", 0, 1 },
    { "TSavePictureDialog", AX_SAVEDIALOG, "Dialogs", 0, 0, 0, 1, 0, NULL, p_filedlg, "", 0, 1 },
    { "TPrintDialog", 0, "Dialogs", 0, 0, 0, 1, 0, NULL, p_printdlg, "", 0, 1 },
    { "TPrinterSetupDialog", 0, "Dialogs", 0, 0, 0, 1, 0, NULL, p_component, "", 0, 1 },
    { "TDataSource", 0, "Data Controls", 0, 0, 0, 1, 0, NULL, p_datasource, "OnDataChange OnStateChange OnUpdateData", 0, 1 },
    { "TDBGrid", AX_STRINGGRID, "Data Controls", 320, 120, 0, 0, 1, NULL, p_dbgrid,
      "OnCellClick OnTitleClick OnColEnter OnColExit OnDrawColumnCell OnDrawDataCell OnDblClick " FOCUS_EV, 0, 1 },
    { "TDBNavigator", AX_PANEL, "Data Controls", 240, 25, 0, 0, 0, NULL, p_dbnav, "OnClick BeforeAction", 0, 1, "TDataControl" },
    { "TDBText", AX_LABEL, "Data Controls", 65, 17, 0, 0, 0, NULL, p_dbtext, CLICKS, 0, 1 },
    { "TDBEdit", AX_EDIT, "Data Controls", 121, 23, 0, 0, 1, NULL, p_dbedit, "OnChange OnClick OnDblClick " FOCUS_EV, 0, 1 },
    { "TDBMemo", AX_MEMO, "Data Controls", 185, 89, 0, 0, 1, NULL, p_dbmemo, "OnChange OnClick OnDblClick " FOCUS_EV, 0, 1 },
    { "TDBImage", AX_IMAGE, "Data Controls", 105, 105, 0, 0, 0, NULL, p_dbimage, "OnClick", 0, 1 },
    { "TDBListBox", AX_LISTBOX, "Data Controls", 121, 97, 0, 0, 1, NULL, p_dblist, CLICKS " " FOCUS_EV, 0, 1 },
    { "TDBComboBox", AX_COMBOBOX, "Data Controls", 145, 23, 0, 0, 1, NULL, p_dbcombo,
      "OnChange OnSelect OnClick OnDblClick " FOCUS_EV, 0, 1 },
    { "TDBCheckBox", AX_CHECKBOX, "Data Controls", 97, 17, 0, 0, 1, "Caption", p_dbcheck, "OnClick " FOCUS_EV, 0, 1 },
    { "TDBRadioGroup", AX_GROUPBOX, "Data Controls", 185, 105, 0, 0, 0, "Caption", p_dbradio, "OnClick OnChange", 0, 1,
      "TRadioGroup" },
    { "TDBLookupListBox", AX_LISTBOX, "Data Controls", 121, 97, 0, 0, 1, NULL, p_dblookup, CLICKS " " FOCUS_EV, 0, 1 },
    { "TDBLookupComboBox", AX_COMBOBOX, "Data Controls", 145, 23, 0, 0, 1, NULL, p_dblookup,
      "OnChange OnSelect OnClick OnDblClick " FOCUS_EV, 0, 1 },
};
const int dc_count = (int)(sizeof(dc_classes) / sizeof(dc_classes[0]));

const ClassDef *dc_find(const char *cls)
{
    for (int i = 0; i < dc_count; i++)
        if (!strcmp(dc_classes[i].cls, cls))
            return &dc_classes[i];
    return NULL;
}

int dc_is_event(const char *name)
{
    return (name[0] == 'O' && name[1] == 'n' && isupper((unsigned char)name[2]) && !strchr(name, '.')) ||
           !strcmp(name, "BeforeAction");
}

int dc_is(const char *classes, const char *cls)
{
    size_t n = strlen(cls);
    for (const char *s = classes; s && *s;) {
        size_t k = strcspn(s, " ");
        if (k == n && !_strnicmp(s, cls, n))
            return 1;
        s += k + (s[k] == ' ');
    }
    return 0;
}

/* the n-th name of a list, -1 none */
int dc_enum_value(const PropDef *p, const char *name)
{
    if (!p->values || !name)
        return -1;
    size_t n = strlen(name);
    int i = 0;
    for (const char *s = p->values; *s; i++) {
        const char *e = strchr(s, ' ');
        size_t k = e ? (size_t)(e - s) : strlen(s);
        if (k == n && !strncmp(s, name, n))
            return i;
        if (!e)
            break;
        s = e + 1;
    }
    return -1;
}

const char *dc_enum_name(const PropDef *p, int v, char *out, size_t n)
{
    out[0] = 0;
    int i = 0;
    for (const char *s = p->values; s && *s; i++) {
        const char *e = strchr(s, ' ');
        size_t k = e ? (size_t)(e - s) : strlen(s);
        if (i == v) {
            snprintf(out, n, "%.*s", (int)k, s);
            break;
        }
        if (!e)
            break;
        s = e + 1;
    }
    return out;
}

int dc_set_value(const PropDef *p, const char *text)
{
    int flags = 0;
    char name[64];
    for (const char *s = text ? text : ""; *s;) {
        while (*s == '[' || *s == ' ' || *s == ',' || *s == ']')
            s++;
        size_t k = strcspn(s, " ,]");
        if (!k)
            break;
        snprintf(name, sizeof(name), "%.*s", (int)k, s);
        int v = dc_enum_value(p, name);
        if (v >= 0)
            flags |= 1 << v;
        s += k;
    }
    return flags;
}

static int by_name(const void *a, const void *b)
{
    return _stricmp((*(const PropDef *const *)a)->name, (*(const PropDef *const *)b)->name);
}

void dc_props(const ClassDef *cd, void (*fn)(const PropDef *p, void *data), void *data)
{
    const PropDef *list[64];
    int n = 0;
    if (cd->props == dc_form) {
        for (const PropDef *p = dc_form; p->name; p++)
            list[n++] = p;
    } else {
        if (cd->line) {                     /* (all in its own) */
        } else if (!cd->nonvisual)
            for (const PropDef *p = dc_common; p->name; p++)
                list[n++] = p;
        else {
            static const PropDef pos[] = { { "Left", PT_INT, NULL, "", NULL, NULL },
                                           { "Top", PT_INT, NULL, "", NULL, NULL } };
            list[n++] = &pos[0], list[n++] = &pos[1];
        }
        if (cd->focusable)
            for (const PropDef *p = dc_focus; p->name; p++)
                list[n++] = p;
        for (const PropDef *p = cd->props; p->name && n < 64; p++) {
            int dup = 0;                    /* (a class's own Enabled, Tag: not twice) */
            for (int i = 0; i < n; i++)
                dup |= !strcmp(list[i]->name, p->name);
            if (!dup)
                list[n++] = p;
        }
    }
    qsort(list, (size_t)n, sizeof(*list), by_name);
    for (int i = 0; i < n; i++)
        fn(list[i], data);
}

struct find_ctx {
    const char *name;
    const PropDef *found;
};

static void find_one(const PropDef *p, void *data)
{
    struct find_ctx *f = data;
    if (!f->found && !_stricmp(p->name, f->name))
        f->found = p;
}

const PropDef *dc_prop(const ClassDef *cd, const char *name)
{
    struct find_ctx f = { name, NULL };
    dc_props(cd, find_one, &f);
    return f.found;
}

/* ---- by-name properties (A6b) ------------------------------------------------------------------------------ */

int dc_color_ok(const char *t)
{
    if (!t || !*t)
        return 0;
    if (t[0] == 'c' && t[1] == 'l') {
        size_t k = strlen(t);
        for (const char *p = COLORS; *p;) {
            size_t n = strcspn(p, " ");
            if (n == k && !_strnicmp(p, t, k))
                return 1;
            p += n;
            while (*p == ' ')
                p++;
        }
        return 0;
    }
    const char *s = t + (*t == '$' || *t == '-');
    if (!*s)
        return 0;
    for (; *s; s++)
        if (t[0] == '$' ? !isxdigit((unsigned char)*s) : !isdigit((unsigned char)*s))
            return 0;
    return 1;
}

int dc_member_value(const PropDef *p, const char *text, AxValue *v, char *buf, size_t n)
{
    memset(v, 0, sizeof(*v));
    switch (p->type) {
    case PT_BOOL:
        v->type = AXV_BOOL;
        v->i = !_stricmp(text, "True");
        return 0;
    case PT_INT:
        v->type = AXV_INT;
        v->i = strtoll(text, NULL, 10);
        return 0;
    case PT_COLOR:                          /* a name as a string, a number as Delphi's TColor ($00BBGGRR) */
        if (!dc_color_ok(text))
            return -1;
        if (text[0] == 'c') {
            v->type = AXV_STR;
            snprintf(buf, n, "%s", text);
            v->s = buf;
        } else {
            v->type = AXV_INT;
            v->i = text[0] == '$' ? (long long)(int32_t)strtoul(text + 1, NULL, 16) : strtoll(text, NULL, 10);
        }
        return 0;
    case PT_STR: {
        char *s = xfm_unquote(text);
        snprintf(buf, n, "%s", s ? s : "");
        free(s);
        v->type = AXV_STR;
        v->s = buf;
        return 0;
    }
    default:                                /* a set ("[fsBold, fsItalic]"), an enum's name: their text */
        snprintf(buf, n, "%s", text);
        v->type = AXV_STR;
        v->s = buf;
        return 0;
    }
}

void dc_apply_member(AxControl *c, const PropDef *p, const char *text)
{
    AxValue v;
    char buf[512];
    if (!dc_member_value(p, text, &v, buf, sizeof(buf)))
        ax_member_set(c, p->name, NULL, 0, &v);
}