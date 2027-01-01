#ifndef HPP_GUARD_MEIOS_UNIT_ACCEPTED_FORMS_COVERAGE_H
#define HPP_GUARD_MEIOS_UNIT_ACCEPTED_FORMS_COVERAGE_H

#include "accepted_forms.h"
#include "accepted_form_spellings.h"

#include <cstddef>
#include <iterator>
#include <optional>
#include <string_view>

namespace accepted
{

// A form no committed row can measure carries the reason instead; one carrying neither is an empty cell, not a
// claim, which the assertion below refuses.
struct coverage
{
    form named;
    std::string_view record;
    std::string_view keys;
    std::string_view reason;
};

// Paired by index against the vocabulary, and paired both ways against the records themselves by
// the stem beside this header: a form here naming no row fails, and a row no form names fails.
inline constexpr coverage form_coverage[] = {
    { form::integer_literal, "expressions", "n01", "" },
    { form::real_literal, "expressions", "n02", "" },
    { form::nonfinite_real, "expressions", "n45 n46 n47 n48 n49 n50 n51 n52 n53 n54 n55 n56 n57 n58 n59 n60 n61 n62 n63 n64 n65 n66 n67 n68 n69 n70 n71 n72 n73 n74 n75", "" },
    { form::nonfinite_math, "expressions", "m15 m16 m17 m18 m19 m20 m21 m22 m23 m24 m25 m26 m27 m28 m29 m30 m31 m32 m33 m34 m35 m36 m37 m38 m39 m40 m41 m42 m43", "" },
    { form::string_literal, "expressions", "n03", "" },
    { form::string_literal_double_quoted, "expressions", "t34 t35 t36 t37", "" },
    { form::true_literal, "expressions", "n04", "" },
    { form::false_literal, "expressions", "n05", "" },
    { form::expression_comment, "expressions", "n43 n44", "" },
    { form::parenthesized_group, "expressions", "e16 n08", "" },
    { form::name_reference, "expressions", "n06", "" },
    { form::pi_constant, "expressions", "n07", "" },
    { form::unary_minus, "expressions", "e14 n09", "" },
    { form::unary_plus, "expressions", "n10 n11", "" },
    { form::logical_not, "expressions", "t13 t14", "" },
    { form::addition, "expressions", "e01 e03 e05 e07 e09 e12 n12", "" },
    { form::subtraction, "expressions", "e02 e04 e06 e08 e10 e13 n13 t08", "" },
    { form::multiplication, "expressions", "e17 n14", "" },
    { form::true_division, "expressions", "e15 n15 n36 t09", "" },
    { form::floor_division, "expressions", "n16 n17 n18 t10", "" },
    { form::modulo, "expressions", "n19 n20 n21 t11", "" },
    { form::power, "expressions", "n22 n23 t12", "" },
    { form::less_than, "expressions", "n24", "" },
    { form::less_or_equal, "expressions", "n25", "" },
    { form::greater_than, "expressions", "n26", "" },
    { form::greater_or_equal, "expressions", "n27", "" },
    { form::numeric_equality, "expressions", "n28", "" },
    { form::numeric_inequality, "expressions", "n29", "" },
    { form::chained_comparison, "expressions", "n30 n31", "" },
    { form::string_equality, "expressions", "e11 t76 t77", "" },
    { form::logical_and, "expressions", "n32 n33 n39 n40", "" },
    { form::logical_or, "expressions", "n34 n35 n37 n38 n41", "" },
    { form::conditional, "expressions", "t15 t16 t17 n42", "" },
    { form::mapping_membership, "expressions", "e18 d07", "" },
    { form::string_membership, "expressions", "t18 t19 t20 t21", "" },
    { form::mapping_subscript, "expressions", "e19 c01 c02 c03", "" },
    { form::sequence_subscript, "expressions", "s01 s03 s05", "" },
    { form::negative_index, "expressions", "s02 s04", "" },
    { form::dotted_member, "expressions", "p01 p02 p03", "" },
    { form::string_concatenation, "expressions", "t01 t02 t03 t04 t05 t06 t07", "" },
    { form::string_truth, "expressions", "t13 t14", "" },
    { form::named_split, "expressions", "t22 t23 t24 t25 t26 t27 t28 t29 t30 t31 t32 t33", "" },
    { form::mapping_literal, "expressions", "d01 d02 d03 d04 d05 d06 d07 d08 d09 d10", "" },
    { form::auxiliary_document_load, "expressions", "e20 e21 e22 e23", "" },
    { form::absolute_value, "", "",
      "upstream's expression globals carry the mathematics module and the two reducers and no "
      "builtins at all, so the absolute value refuses there and renders here; there is no "
      "upstream rendering to measure and the difference is held by the reviewed divergence "
      "div_absolute_value instead" },
    { form::arc_cosine, "expressions", "m01", "" },
    { form::arc_sine, "expressions", "m02", "" },
    { form::arc_tangent, "expressions", "m03", "" },
    { form::arc_tangent_of_two, "expressions", "m04", "" },
    { form::ceiling, "expressions", "m05", "" },
    { form::cosine, "expressions", "m06", "" },
    { form::to_degrees, "expressions", "m07", "" },
    { form::floor, "expressions", "m08", "" },
    { form::maximum, "expressions", "m09", "" },
    { form::minimum, "expressions", "m10", "" },
    { form::to_radians, "expressions", "m11", "" },
    { form::sine, "expressions", "m12", "" },
    { form::square_root, "expressions", "m13", "" },
    { form::tangent, "expressions", "m14", "" },
    { form::radians_tag, "unit_tags", "!radians", "" },
    { form::degrees_tag, "unit_tags", "!degrees", "" },
    { form::meters_tag, "unit_tags", "!meters", "" },
    { form::millimeters_tag, "unit_tags", "!millimeters", "" },
    { form::foot_tag, "unit_tags", "!foot", "" },
    { form::inches_tag, "unit_tags", "!inches", "" },
    { form::document_sequence, "", "",
      "selected by the auxiliary document's own bytes and never by an expression -- the same "
      "load reads a document with or without a sequence at its root -- so no committed record "
      "measures it and the native_yaml stems assert it at the reader's own tier" },
    { form::alias, "", "",
      "selected by the document's bytes and never by an expression, as the sequence-rooted "
      "document is; asserted at the reader's own tier by the native_yaml_alias stem" },
    { form::merge_key, "", "",
      "selected by the document's bytes and never by an expression, as the sequence-rooted "
      "document is; asserted at the reader's own tier by the native_yaml_merge stem" },
    { form::duplicate_key, "", "",
      "selected by the document's bytes and never by an expression, as the sequence-rooted "
      "document is; asserted at the reader's own tier by the native_yaml stem" },
    { form::non_string_key, "", "",
      "selected by the document's bytes and never by an expression, as the sequence-rooted "
      "document is; asserted at the reader's own tier by the native_yaml stem, and the subscript "
      "that refuses it held by the reviewed divergence non_text_mapping_key" },
    { form::global_constant, "expressions", "n76 n77 n78 n79 n80 n81 n82 n83 n84", "" },
    { form::math_head, "expressions", "n85 n86 n87 n88 n89 n90 n91 n92 n93", "" },
    { form::python_head, "expressions", "n94 n95 n96 n97", "" },
    { form::none_literal, "expressions", "n98 n99 n100 n101 n102", "" },
    { form::not_in, "expressions", "t38 t39", "" },
    { form::is_none, "expressions", "n103 n104 n105", "" },
    { form::xacro_helper, "expressions", "n106 n107 t40 t41 t42 t43 t44 t45", "" },
    { form::string_repetition, "expressions", "t46 t47 t48 t49 t50 t51 t52 t53 t54 t55 t56 t57 t58 t59 t60 t61 t62 t63", "" },
    { form::string_ordering, "expressions", "t64 t65 t66 t67 t68 t69 t70 t71 t72 t73 t74 t75 t78 t79 t80", "" },
    { form::split_count, "expressions", "t81 t82 t83 t84 t85 t86 t87 t88 t89 t90 t91 t92 t93 t94 t95 t96 t97 t98 t99 t100 t101 t102 t103 t104 t105 t106 t107 t108 t109 t110 t111 t112 t113 t114 t115 t116 t117 t118 t119 t120 t121 t122 t123 t124 t125 t126 t127 t128 t129 t130 t131", "" },
    { form::format_operator, "expressions",
      "t132 t133 t134 t135 t136 t137 t138 t139 t140 t141 t142 t143 t144 t145 t146 t147 t148 t149 t150 t151 t152 t153 t154 t155 t156 t157 t158 t159 t160 t161 t162 t163 t164 t165 "
      "t166 t167 t168 t169 t170 t171 t172 t173 t174 t175 t176 t177 t178 t179 t180 t181 t182 t183 t184 t185 t186 t187 t188 t189 t190 t191 t192 t193 t194 t195 t196 t197 t198 t199 "
      "t200 t201 t202 t203 t204 t205 t206 t207 t208 t209 t210 t211 t212 t213 t214 t215 t216 t217 t218 t219 t220 t221 t222 t223 t224 t225 t226 t227 t228 t229 t230 t231 t232 t233 "
      "t234 t235 t236 t237 t238 t239 t240 t241 t242 t243 t244 t245 t246 t247 t248 t249 t250 t251 t252 t253 t254 t255 t256 t257 t258 t259 t260 t261 t262 t263 t264 t265 t266 t267 "
      "t268 t269 t270 t271 t272 t273 t274 t275 t276 t277 t278 t279 t280 t281 t282 t283 t323 t324 t325 t326 t327 t328 t329 t330 l93 l94 l95 l96 l97 l98 l99 l100 l101 l102 l103 "
      "l104 l105 l106 l107 l108 l109 l110 l111 l112 l113 l114 l115 l116 l117 l118 l119 l120 l121 l122 l123 l124",
      "" },
    { form::format_argument_list, "expressions",
      "t284 t285 t286 t287 t288 t289 t290 t291 t292 t293 t294 t295 t296 t297 t298 t299 t300 t301 t302 t303 t304 t305 t306 t307 t308 t309 t310 l125 l126",
      "" },
    { form::format_mapping, "expressions", "t311 t312 t313 t314 t315 t316 t317 t318 t319 t320 t321 t322 l127", "" },
    // The unit-tag record keys its rows by tag, so this form names the tags whose rows carry an expression operand.
    { form::unit_tag_expression, "unit_tags", "!radians !degrees !meters", "" },
    { form::list_literal, "expressions", "l01 l02 l03 l04 l05 l06 l07 l08 l09 l10 l11 l12 l13 l14 l15 l16 l17 l18", "" },
    { form::sequence_membership, "expressions",
      "l19 l20 l21 l22 l23 l24 l25 l26 l27 l28 l29 l30 l31 l32 l33 l34 l35 l36 l37 l38 l39 l40 l41 l42 l43 l44 l45 l46 l47 l48",
      "" },
    { form::container_equality, "expressions",
      "l49 l50 l51 l52 l53 l54 l55 l56 l57 l58 l59 l60 l61 l62 l63 l64 l65 l66 l67 l68 l69 l70 l71 l72 l73 l74 l75 l76 l77 l78 l79 l80 l81 l82 l83 l84 l85 l86 l87 l88 l89 l90 l91 "
      "l92",
      "" },
    { form::sequence_slice, "expressions",
      "l128 l129 l130 l131 l132 l133 l134 l135 l136 l137 l138 l139 l140 l141 l142 l143 l144 l145 l146 l147 l148 l149 l150 l151 l152 l153 l154 l155 l156 l157 l158 l159 l160 l161 "
      "l162 l163 l164 l165",
      "" },
    { form::sequence_concatenation, "expressions", "l166 l167 l168 l169 l170 l171 l172 l173 l174 l175 l176 l177 l178 l179 l180 l181 l182", "" },
    { form::sequence_repetition, "expressions", "l183 l184 l185 l186 l187 l188 l189 l190 l191 l192 l193 l194 l195 l196 l197 l198 l199", "" },
    { form::python_builtin_call, "expressions",
      "l200 l201 l202 l203 l204 l205 l206 l207 l208 l209 l210 l211 l212 l213 l214 l215 l216 l217 l218 l219 l220 l221 l222 l223 l224 l225 l226 l227 l228 l229 l230 l231 l232 l233 "
      "l234 l235 l236 l237 l238 l239 l240 l241 l242 l243 l244 l245 l246 l247 l248 l249 l250 l251 l252 l253",
      "" },
    { form::string_lowering, "expressions", "l254 l255 l256 l257 l258 l259", "" },
    { form::string_replacement, "expressions",
      "l260 l261 l262 l263 l264 l265 l266 l267 l268 l269 l270 l271 l272 l273 l274 l275 l276 l277 l278 l279 l280 l281 l282 l283 l284 l285 l286 l287 l288 l289",
      "" },
    { form::keys_view, "expressions",
      "l290 l291 l292 l293 l294 l295 l296 l297 l298 l299 l300 l301 l302 l303 l304 l305 l306 l307 l308 l309 l310 l311 l312 l313 l314 l315 l316 l317 l318 l319 l320 l321 l322 l323",
      "" },
    { form::list_comprehension, "expressions",
      "l324 l325 l326 l327 l328 l329 l330 l331 l332 l333 l334 l335 l336 l337 l338 l339 l340 l341 l342 l343 l344 l345 l346 l347 l348 l349 l350 l351 l352 l353 l354 l355 l356 l357 "
      "l358 l359 l360 l361 l362 l363 l364 l365 l366 l367 l368 l369 l370 l371 l372 l373 l374 l375 l376 l377 l378",
      "" },
    { form::integer_shift, "expressions", "n108 n109 n110 n111 n112 n113 n114 n115 n116 n117 n118 n119", "" },
    { form::bitwise_operation, "expressions", "n120 n121 n122 n123 n124 n125 n126 n127 n128 n129 n130 n131 n132 n133 n134 n135 n136", "" }
};

inline constexpr std::size_t form_coverage_count = std::size(form_coverage);

constexpr bool form_coverage_is_paired()
{
    for(std::size_t at = 0; at < form_coverage_count; ++at)
        if(form_coverage[at].named != static_cast<form>(at))
            return false;
    return true;
}

constexpr bool form_coverage_is_answered()
{
    for(const coverage &one : form_coverage)
        if(one.keys.empty() == one.reason.empty())
            return false;
    return true;
}

static_assert(form_coverage_is_paired(), "each row sits at the index of the form it covers");
static_assert(form_coverage_count == form_count, "every accepted form carries a coverage row");
static_assert(form_coverage_is_answered(), "each form names its rows or the reason it has none");

inline const coverage &coverage_of(form one)
{
    return form_coverage[static_cast<std::size_t>(one)];
}

}

#endif
