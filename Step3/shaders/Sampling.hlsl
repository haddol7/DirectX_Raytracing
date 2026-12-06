// Power heuristic, 각 방법에서 Sample 하나씩 뽑는 경우다.
float MisWeight(float sampledPdf, float otherPdf)
{
	float scale = max(sampledPdf, otherPdf);
	if (scale <= 0.0f)
		return 0.0f;
	// 둘 다 같은 값으로 나눠도 제곱 비율은 같다. 큰 PDF의 제곱 Overflow를 피한다.
	float a = sampledPdf / scale;
	float b = otherPdf / scale;
	return a * a / (a * a + b * b);
}
