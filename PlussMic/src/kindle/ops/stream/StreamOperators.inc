namespace {
// A comparison gives a flag stream: it keeps the labels but not the metadata of its operand.
Stream wrap_flag_with_label(const Stream& lhs,
                            const pluss::table::Shelf& out,
                            const std::optional<pluss::table::Shelf>& rhs_label = std::nullopt) {
  if (lhs.has_label()) return Stream::from_shelf(out, *lhs.label());
  if (rhs_label.has_value()) return Stream::from_shelf(out, rhs_label);
  return Stream::from_shelf(out);
}

// Arithmetic keeps the meaning of the values, so the result carries the metadata of the stream operand.
Stream wrap_binary_with_label(const Stream& lhs,
                              const pluss::table::Shelf& out,
                              const std::optional<pluss::table::Shelf>& rhs_label = std::nullopt) {
  return carry_meta(wrap_flag_with_label(lhs, out, rhs_label), lhs);
}
} // namespace

Stream Stream::compare(double other, pluss::table::ShelfBinaryCompareOp op) const {
  PLUSS_CHECK(defined(), "Stream::compare: undefined operand");
  return wrap_flag_with_label(*this, to_shelf().compare(other, op));
}

Stream Stream::compare(std::string_view other, pluss::table::ShelfBinaryCompareOp op) const {
  PLUSS_CHECK(defined(), "Stream::compare: undefined operand");
  return wrap_flag_with_label(*this, to_shelf().compare(other, op));
}

Stream Stream::compare(const Stream& other, pluss::table::ShelfBinaryCompareOp op) const {
  PLUSS_CHECK(defined() && other.defined(), "Stream::compare: undefined operand");
  return wrap_flag_with_label(*this, to_shelf().compare(other.to_shelf(), op), copy_label(other));
}

#define PLUSS_STREAM_NAMED_COMPARE(method, op)                             \
  Stream Stream::method(double other) const { return compare(other, op); } \
  Stream Stream::method(std::string_view other) const { return compare(other, op); } \
  Stream Stream::method(const Stream& other) const { return compare(other, op); }

PLUSS_STREAM_NAMED_COMPARE(eq, pluss::table::ShelfBinaryCompareOp::Eq)
PLUSS_STREAM_NAMED_COMPARE(ne, pluss::table::ShelfBinaryCompareOp::Ne)
PLUSS_STREAM_NAMED_COMPARE(lt, pluss::table::ShelfBinaryCompareOp::Lt)
PLUSS_STREAM_NAMED_COMPARE(le, pluss::table::ShelfBinaryCompareOp::Le)
PLUSS_STREAM_NAMED_COMPARE(gt, pluss::table::ShelfBinaryCompareOp::Gt)
PLUSS_STREAM_NAMED_COMPARE(ge, pluss::table::ShelfBinaryCompareOp::Ge)
#undef PLUSS_STREAM_NAMED_COMPARE

Stream Stream::between(double lo, double hi, bool inclusive) const {
  PLUSS_CHECK(defined(), "Stream::between: undefined operand");
  return wrap_flag_with_label(*this, to_shelf().between(lo, hi, inclusive));
}

Stream Stream::between(double lo, double hi, bool include_left, bool include_right) const {
  PLUSS_CHECK(defined(), "Stream::between: undefined operand");
  return wrap_flag_with_label(*this, to_shelf().between(lo, hi, include_left, include_right));
}

Stream Stream::between(std::string_view lo, std::string_view hi, bool inclusive) const {
  PLUSS_CHECK(defined(), "Stream::between: undefined operand");
  return wrap_flag_with_label(*this, to_shelf().between(lo, hi, inclusive));
}

Stream Stream::between(std::string_view lo, std::string_view hi, bool include_left, bool include_right) const {
  PLUSS_CHECK(defined(), "Stream::between: undefined operand");
  return wrap_flag_with_label(*this, to_shelf().between(lo, hi, include_left, include_right));
}

Stream Stream::between(const Stream& lo, const Stream& hi, bool inclusive) const {
  return between(lo, hi, inclusive, inclusive);
}

Stream Stream::between(const Stream& lo, const Stream& hi, bool include_left, bool include_right) const {
  PLUSS_CHECK(defined() && lo.defined() && hi.defined(), "Stream::between: undefined operand");
  return wrap_flag_with_label(*this,
      to_shelf().between(lo.to_shelf(), hi.to_shelf(), include_left, include_right));
}

#define PLUSS_STREAM_NAMED_BINARY(method)                                      \
  Stream Stream::method(double other) const {                                  \
    PLUSS_CHECK(defined(), "Stream::" #method ": undefined operand");        \
    return wrap_binary_with_label(*this, to_shelf().method(other));            \
  }                                                                            \
  Stream Stream::method(const Stream& other) const {                           \
    PLUSS_CHECK(defined() && other.defined(),                                  \
                "Stream::" #method ": undefined operand");                   \
    return wrap_binary_with_label(*this, to_shelf().method(other.to_shelf()),  \
                                  copy_label(other));                          \
  }

PLUSS_STREAM_NAMED_BINARY(radd)
PLUSS_STREAM_NAMED_BINARY(rsub)
PLUSS_STREAM_NAMED_BINARY(rmul)
PLUSS_STREAM_NAMED_BINARY(rdiv)
PLUSS_STREAM_NAMED_BINARY(truediv)
PLUSS_STREAM_NAMED_BINARY(rtruediv)
PLUSS_STREAM_NAMED_BINARY(floordiv)
PLUSS_STREAM_NAMED_BINARY(rfloordiv)
PLUSS_STREAM_NAMED_BINARY(rmod)
PLUSS_STREAM_NAMED_BINARY(rpow)
#undef PLUSS_STREAM_NAMED_BINARY

#define PLUSS_STREAM_NAMED_LOGIC(method)                                       \
  Stream Stream::method(const Stream& other) const {                           \
    PLUSS_CHECK(defined() && other.defined(),                                  \
                "Stream::" #method ": undefined operand");                   \
    return wrap_flag_with_label(*this, to_shelf().method(other.to_shelf()),    \
                                copy_label(other));                            \
  }

PLUSS_STREAM_NAMED_LOGIC(land)
PLUSS_STREAM_NAMED_LOGIC(rand)
PLUSS_STREAM_NAMED_LOGIC(lor)
PLUSS_STREAM_NAMED_LOGIC(ror)
PLUSS_STREAM_NAMED_LOGIC(lxor)
PLUSS_STREAM_NAMED_LOGIC(rxor)
#undef PLUSS_STREAM_NAMED_LOGIC

#define PLUSS_SIGNAL_DEFINE_MATH_OP(OP)                                                     \
  Stream operator OP(const Stream& lhs, double rhs) {                                       \
    PLUSS_CHECK(lhs.defined(), "Stream operator" #OP ": lhs undefined");                    \
    return wrap_binary_with_label(lhs, lhs.to_shelf() OP rhs);                             \
  }                                                                                          \
  Stream operator OP(double lhs, const Stream& rhs) {                                       \
    PLUSS_CHECK(rhs.defined(), "Stream operator" #OP ": rhs undefined");                    \
    return wrap_binary_with_label(rhs, lhs OP rhs.to_shelf());                             \
  }                                                                                          \
  Stream operator OP(const Stream& lhs, const Stream& rhs) {                                \
    PLUSS_CHECK(lhs.defined(), "Stream operator" #OP ": lhs undefined");                    \
    PLUSS_CHECK(rhs.defined(), "Stream operator" #OP ": rhs undefined");                    \
    return wrap_binary_with_label(lhs, lhs.to_shelf() OP rhs.to_shelf(), copy_label(rhs)); \
  }

#define PLUSS_SIGNAL_DEFINE_CMP_OP(OP)                                                      \
  Stream operator OP(const Stream& lhs, double rhs) {                                       \
    PLUSS_CHECK(lhs.defined(), "Stream operator" #OP ": lhs undefined");                    \
    return wrap_flag_with_label(lhs, lhs.to_shelf() OP rhs);                             \
  }                                                                                          \
  Stream operator OP(double lhs, const Stream& rhs) {                                       \
    PLUSS_CHECK(rhs.defined(), "Stream operator" #OP ": rhs undefined");                    \
    return wrap_flag_with_label(rhs, lhs OP rhs.to_shelf());                             \
  }                                                                                          \
  Stream operator OP(const Stream& lhs, const Stream& rhs) {                                \
    PLUSS_CHECK(lhs.defined(), "Stream operator" #OP ": lhs undefined");                    \
    PLUSS_CHECK(rhs.defined(), "Stream operator" #OP ": rhs undefined");                    \
    return wrap_flag_with_label(lhs, lhs.to_shelf() OP rhs.to_shelf(), copy_label(rhs)); \
  }

PLUSS_SIGNAL_DEFINE_MATH_OP(+)
PLUSS_SIGNAL_DEFINE_MATH_OP(-)
PLUSS_SIGNAL_DEFINE_MATH_OP(*)
PLUSS_SIGNAL_DEFINE_MATH_OP(/)
PLUSS_SIGNAL_DEFINE_MATH_OP(%)

PLUSS_SIGNAL_DEFINE_CMP_OP(==)
PLUSS_SIGNAL_DEFINE_CMP_OP(!=)
PLUSS_SIGNAL_DEFINE_CMP_OP(<)
PLUSS_SIGNAL_DEFINE_CMP_OP(<=)
PLUSS_SIGNAL_DEFINE_CMP_OP(>)
PLUSS_SIGNAL_DEFINE_CMP_OP(>=)

#undef PLUSS_SIGNAL_DEFINE_MATH_OP
#undef PLUSS_SIGNAL_DEFINE_CMP_OP
