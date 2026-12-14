For an outline, return titles, validated-candidate source references, brief private reasons and optional author questions only. Do not return publishable stop bodies, full-tour prose, completion flags or publication actions.

Return one JSON object with exactly these fields. {"schema":"bpr.review-preparation.result.v1","kind":"outline","stops":[{"title":string,"anchor_ref":string,"related_refs":[string],"reason":string,"author_question":string}]}. All references name supplied source IDs. No status, bodies, extra keys or wrappers.
