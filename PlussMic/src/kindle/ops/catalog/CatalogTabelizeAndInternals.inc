pluss::table::DataFrame Catalog::tabelize(const TabelizePolicy& policy) const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");
  if (empty()) return pluss::table::DataFrame(std::vector<std::pair<std::string, pluss::table::Shelf>>{});
  // Called with the default policy: the policy the Catalog carries decides.
  const TabelizePolicy plain{};
  if (const auto carried = impl_ref_().policy_;
      carried && policy.align == plain.align && policy.align_by == plain.align_by && policy.fill == plain.fill &&
      !policy.fill_scalar && policy.fills.empty() && !policy.anchor && policy.include_label_feature == plain.include_label_feature)
    return tabelize(*carried);

  const auto plan = [&] {
    if (policy.align != Align::Strict) return build_alignment_plan(impl_ref_().keys_, impl_ref_().streams_, policy);
    try {
      return build_alignment_plan(impl_ref_().keys_, impl_ref_().streams_, policy);
    } catch (const pluss::Error&) {
      PLUSS_FAIL_FROM("Catalog::tabelize: the keys differ in length or labels, and padding is opt-in. Pad with nulls by "
                      "tabelize({.align = Align::Outer}), with a value by adding .fill = FillPolicy::Scalar and "
                      ".fill_scalar, or pass a RaggedPolicy with absent = Null or Fill",
                      std::current_exception());
    }
  }();
  auto case_axis = plan.label_axis;

  std::vector<std::pair<std::string, pluss::table::Shelf>> out_cols;
  out_cols.reserve(impl_ref_().streams_.size());
  for (std::size_t i = 0; i < impl_ref_().streams_.size(); ++i) {
    auto t = build_aligned_shelf(impl_ref_().streams_[i], plan.source_index_by_stream[i], policy, impl_ref_().keys_[i],
                                 &case_axis);
    out_cols.emplace_back(impl_ref_().keys_[i], std::move(t));
  }

  if (policy.include_label_feature) {
    std::unordered_set<std::string> names;
    names.reserve(out_cols.size() * 2);
    for (const auto& c : out_cols) names.insert(c.first);
    std::string case_name = policy.label_feature;
    const bool case_name_taken = names.find(case_name) != names.end();
    if (!case_name_taken) {
      out_cols.emplace_back(case_name, case_axis);
    } else {
      switch (policy.collision) {
        case CollisionPolicy::Error:
          pluss::codem::throw_error("Catalog::tabelize: label feature name collision '" + case_name + "'");
          break;
        case CollisionPolicy::Suffix:
          case_name = unique_label_feature_name(case_name, names);
          out_cols.emplace_back(std::move(case_name), case_axis);
          break;
        case CollisionPolicy::Overwrite:
          for (auto& c : out_cols) {
            if (c.first == case_name) {
              c.second = case_axis;
              break;
            }
          }
          break;
      }
    }
  }
  return pluss::table::DataFrame(std::move(out_cols), std::move(case_axis));
}

Catalog::const_iterator Catalog::begin() const {
  return keys().begin();
}

Catalog::const_iterator Catalog::end() const {
  return keys().end();
}

const detail::CatalogImpl& Catalog::impl_ref_() const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");
  return *impl_;
}

detail::CatalogImpl& Catalog::mut_impl_() {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");
  if (impl_.use_count() > 1) {
    std::vector<std::pair<std::string, Stream>> copied;
    copied.reserve(impl_ref_().keys_.size());
    for (std::size_t i = 0; i < impl_ref_().keys_.size(); ++i) {
      copied.emplace_back(impl_ref_().keys_[i], impl_ref_().streams_[i]);
    }
    auto title = impl_ref_().title_;
    auto policy = impl_ref_().policy_;
    auto levels = impl_ref_().levels_;
    impl_ = pluss::msharp::make_intrusive<detail::CatalogImpl>(std::move(copied));
    impl_->title_ = std::move(title);
    impl_->policy_ = std::move(policy);
    impl_->levels_ = std::move(levels);
  }
  return *impl_;
}

pluss::table::DataFrame Catalog::tabelize(const RaggedPolicy& policy) const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");
  const auto layout = RaggedLayout::of(*this, policy, "Catalog::tabelize");  // Exact / loss = Error are enforced here
  // Padding is opt-in: a ragged Catalog needs absent = Null, Fill or a fill
  // mode, or materialize = Pad, to become one table.
  const bool pads = policy.absent != RaggedAbsent::Skip && policy.absent != RaggedAbsent::Error;
  if (!pads && policy.materialize != RaggedMaterialize::Pad) {
    std::optional<std::int64_t> length;
    bool same = true;
    for (const auto& stream : impl_ref_().streams_) {
      if (length && *length != stream.size()) same = false;
      length = stream.size();
    }
    PLUSS_CHECK(same || policy.domain == RaggedDomain::Shortest,
                "Catalog::tabelize: the keys differ in length and the policy does not pad (absent Skip); padding is "
                "opt-in: set absent = Null, Fill (with fill), ForwardFill or BackwardFill, or materialize = Pad");
  }
  (void)layout;
  return tabelize(to_tabelize(policy, "Catalog::tabelize"));
}

pluss::table::DataFrame Catalog::tabelize_fill_(const pluss::mic::FillValue& fill) const {
  TabelizePolicy policy;
  policy.fill = FillPolicy::Scalar;
  policy.fill_scalar = fill;
  return tabelize(policy);
}

pluss::table::DataFrame Catalog::tabelize(const std::unordered_map<std::string, pluss::mic::FillValue>& fills) const {
  for (const auto& [key, value] : fills) PLUSS_CHECK(contains(key), "Catalog::tabelize: fills names an unknown key '" + key + "'", key, keys());
  TabelizePolicy policy;
  policy.fill = FillPolicy::Scalar;
  policy.fills = fills;
  return tabelize(policy);
}
