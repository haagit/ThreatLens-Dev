let lineChart, trendChart, statusChart, cpuChart, ramChart, topIpsChart;
let currentLogPage = 1;

function initDashboard() {
  initLineChart();
  initRealTimeTrendChart();
  initStatusByPolicyChart();
  initLogTable(1);
  initServerCharts();
  initTopIpsChart();
  updateSummaryCards();

  Promise.all([
    updateLineChart("24h"),
    updateRealTimeTrendChart("24h"),
    updateStatusByPolicyChart("24h"),
    updateServerStatus(),
    updateTopIpsData("24h"),
  ]).then(() => {
    setTimeout(scheduleUpdate, 15000);
  });
}

async function scheduleUpdate() {
  const activeLineBtn = document.querySelector(".line-btn-group .btn.active");
  const linePeriod = activeLineBtn
    ? activeLineBtn.getAttribute("data-period")
    : "24h";

  const activeTrendBtn = document.querySelector(".trend-btn-group .btn.active");
  const trendPeriod = activeTrendBtn
    ? activeTrendBtn.getAttribute("data-period")
    : "24h";

  const activeStatusBtn = document.querySelector(
    ".status-btn-group .btn.active",
  );
  const statusPeriod = activeStatusBtn
    ? activeStatusBtn.getAttribute("data-period")
    : "24h";

  const activeIpsBtn = document.querySelector(".ip-btn-group .btn.active");
  const ipsPeriod = activeIpsBtn
    ? activeIpsBtn.getAttribute("data-period")
    : "24h";

  updateSummaryCards();
  await Promise.all([
    updateLineChart(linePeriod),
    updateRealTimeTrendChart(trendPeriod),
    updateStatusByPolicyChart(statusPeriod),
    updateTopIpsData(ipsPeriod),
  ]);

  await updateServerStatus();

  if (currentLogPage === 1) {
    initLogTable(1);
  }

  setTimeout(scheduleUpdate, 15000);
}

function initLineChart() {
  const element = document.getElementById("period-stats");
  if (!element) return;

  const options = {
    chart: {
      type: "area",
      height: 180,
      animations: {
        enabled: false,
      },
      toolbar: { show: false },
      zoom: { enabled: false },
    },
    series: [
      { name: "전체 패킷", data: [] },
      { name: "경고 패킷", data: [] },
      { name: "차단 패킷", data: [] },
    ],
    xaxis: {
      categories: [],
      label: {
        show: true,
        rotate: -45,
        hideOverlappingLabels: false,
      },
    },
    stroke: { curve: "smooth", width: 3 },
    fill: {
      type: "gradient",
      gradient: {
        shadeIntensity: 1,
        opacityFrom: 0.4,
        opacityTo: 0.1,
        stops: [0, 90, 100],
      },
    },
    tooltip: {
      y: {
        formatter: function (val) {
          return val + " 건";
        },
      },
    },
    dataLabels: { enabled: false },
    colors: ["#206bc4", "#f59f00", "#d63939"],
    markers: { size: 4, strokeWidth: 2, hover: { size: 6 } },
    grid: { strokeDashArray: 4 },
    responsive: [
      {
        breakpoint: 0,
        options: {
          chart: { animations: { enabled: false } },
          xaxis: { labels: { show: true } },
        },
      },
    ],
  };

  lineChart = new ApexCharts(element, options);
  lineChart.render();
}

const donutCommonOptions = {
  chart: {
    type: "donut",
    height: 160,
    animations: { enabled: true },
    sparkline: { enabled: false },
  },
  stroke: { width: 2 },
  legend: {
    position: "bottom",
    fontSize: "11px",
    offsetY: 0,
    markers: { width: 8, height: 8 },
  },
  plotOptions: {
    pie: {
      donut: {
        size: "75%",
        labels: {
          show: true,
          total: {
            show: true,
            label: "전체",
            fontSize: "12px",
            fontWeight: 600,
          },
          value: { fontSize: "16px", fontWeight: 700, offsetY: 2 },
        },
      },
    },
  },
  grid: { padding: { top: 0, bottome: 0, left: 0, right: 0 } },
};

function initRealTimeTrendChart() {
  const element = document.getElementById("real-time-trend");
  if (!element) return;

  const options = {
    ...donutCommonOptions,
    series: [0, 0, 0],
    labels: ["허용", "경고", "차단"],
    colors: ["#2fb344", "#f59f00", "#d63939"],
  };

  trendChart = new ApexCharts(element, options);
  trendChart.render();
}

function initStatusByPolicyChart() {
  const element = document.getElementById("status-by-policy");
  if (!element) return;

  const options = {
    ...donutCommonOptions,
    series: [0, 0, 0],
    labels: ["화이트", "블랙", "AI"],
    colors: ["#2fb344", "#d63939", "#0ec7ff"],
  };

  statusChart = new ApexCharts(element, options);
  statusChart.render();
}

function initLogTable(page = 1) {
  currentLogPage = page;
  const logContainer = document.getElementById("log-list");
  if (!logContainer) return;

  const apiUrl = logContainer.dataset.apiUrl;

  fetch(`${apiUrl}?page=${page}`)
    .then((response) => response.json())
    .then(function (data) {
      renderLogTable(data.logs);
      renderPagination(data.pagination);

      document.getElementById("log-start-idx").innerText =
        data.pagination.start_index;
      document.getElementById("log-end-idx").innerText =
        data.pagination.end_index;
      document.getElementById("log-total-entries").innerText =
        data.pagination.total_count;
    })
    .catch(function (error) {
      console.error("Dashboard Log Error:", error);
      logContainer.innerHTML =
        "<tr><td colspan='8' class='text-center text-danger'>데이터 로드 중 오류가 발생했습니다.</td></tr>";
    });
}

function initServerCharts() {
  initCPUChart();
  initRAMChart();
}

function initCPUChart() {
  const element = document.getElementById("cpu-chart");
  if (!element) return;

  const options = {
    chart: {
      height: 100,
      type: "radialBar",
      animations: { enabled: true },
      sparkline: { enabled: true },
    },
    series: [0],
    labels: ["CPU"],
    colors: ["#206bc4"],
    plotOptions: {
      radialBar: {
        hollow: { size: "65%" },
        dataLabels: {
          name: { show: true, fontSize: "10px", offsetY: -10 },
          value: {
            show: true,
            fontSize: "14px",
            offsetY: 5,
            formatter: (val) => val + "%",
          },
        },
      },
    },
  };

  cpuChart = new ApexCharts(element, options);
  cpuChart.render();
}

function initRAMChart() {
  const element = document.getElementById("ram-chart");
  if (!element) return;

  const options = {
    chart: {
      height: 100,
      type: "radialBar",
      animations: { enabled: true },
      sparkline: { enabled: true },
    },
    series: [0],
    labels: ["RAM"],
    colors: ["#2fb344"],
    plotOptions: {
      radialBar: {
        hollow: { size: "65%" },
        dataLabels: {
          name: { show: true, fontSize: "10px", offsetY: -10 },
          value: {
            show: true,
            fontSize: "14px",
            offsetY: 5,
            formatter: (val) => val + "%",
          },
        },
      },
    },
  };

  ramChart = new ApexCharts(element, options);
  ramChart.render();
}

function updateResourceColor(value) {
  if (value >= 90) return "#d63939"; // 위험 (Red)
  if (value >= 70) return "#f76707"; // 주의 (Orange)
  return "#206bc4"; // 정상 (Blue)
}

function initTopIpsChart() {
  const element = document.getElementById("top-ips-chart");
  if (!element) return;

  const options = {
    chart: {
      height: 250,
      type: "bar",
      toolbar: { show: false },
      animations: { enabled: true },
    },
    grid: {
      padding: {
        top: -20,
        bottom: 0,
      },
    },
    plotOptions: {
      bar: {
        horizontal: true,
        barHeight: "50%",
        borderRadius: 4,
      },
    },
    colors: ["#206bc4"],
    series: [{ name: "전체 건수", data: [] }],
    xaxis: { categories: [] },
    dataLabels: { enabled: true },
    tooltip: {
      y: { formatter: (val) => val + " 건" },
    },
  };

  topIpsChart = new ApexCharts(element, options);
  topIpsChart.render();
}

async function updateLineChart(period = "24") {
  const lineElement = document.getElementById("period-stats");
  if (lineElement) {
    try {
      const response = await fetch(
        `${lineElement.dataset.apiUrl}?period=${period}`,
      );
      const data = await response.json();

      lineChart.updateOptions({
        xaxis: { categories: data.labels },
        series: [
          { name: "전체 패킷", data: data.series_all },
          { name: "경고 패킷", data: data.series_warn },
          { name: "차단 패킷", data: data.series_blocked },
        ],
      });
    } catch (e) {
      console.error("Line 차트 업데이트 실패:", e);
    }
  }
}

async function updateRealTimeTrendChart(period = "24h") {
  const trendElement = document.getElementById("real-time-trend");
  if (trendElement) {
    try {
      const response = await fetch(
        `${trendElement.dataset.apiUrl}?period=${period}`,
      );
      const data = await response.json();
      trendChart.updateSeries(data.series);
    } catch (e) {
      console.error("RTT 차트 업데이트 실패:", e);
    }
  }
}

async function updateStatusByPolicyChart(period = "24h") {
  const statusElement = document.getElementById("status-by-policy");
  if (statusElement) {
    try {
      const response = await fetch(
        `${statusElement.dataset.apiUrl}?period=${period}`,
      );
      const data = await response.json();
      statusChart.updateSeries(data.series);
    } catch (e) {
      console.error("SBP 차트 업데이트 실패:", e);
    }
  }
}

async function updateServerStatus() {
  try {
    const response = await fetch("/dashboard/api/server-status/");
    const data = await response.json();

    cpuChart.updateSeries([data.cpu]);
    cpuChart.updateOptions({ colors: [updateResourceColor(data.cpu)] });
    ramChart.updateSeries([data.ram]);

    const ramInfoElement = document.getElementById("ram-info-text");
    if (ramInfoElement) ramInfoElement.innerText = data.ram_info;
  } catch (error) {
    console.error("서버 상태 업데이트 실패:", e);
  }
}

async function updateTopIpsData(period = "24h") {
  const ipsElement = document.getElementById("top-ips-chart");
  if (ipsElement) {
    try {
      const response = await fetch(
        `${ipsElement.dataset.apiUrl}?period=${period}`,
      );
      const data = await response.json();
      topIpsChart.updateOptions({
        xaxis: { categories: data.categories },
        series: [{ name: "전체 건수", data: data.data }],
      });
    } catch (e) {
      console.error("Top IP 데이터 로드 실패:", e);
    }
  }
}

function renderLogTable(logs) {
  const logContainer = document.getElementById("log-list");
  logContainer.innerHTML = "";

  if (!logs || logs.length === 0) {
    logContainer.innerHTML =
      "<tr><td colspan='8' class='text-center py-4'>탐지 내역이 없습니다/</td></tr>";
    return;
  }

  logs.forEach(function (log) {
    let aiClass = "text-muted";
    if (log.ai_score >= log.threshold) aiClass = "text-danger";
    else if (log.ai_score >= log.threshold * 0.8) aiClass = "text-warning";
    else aiClass = "text-success";

    let policyHtml = "";
    if (log.policy_id) {
      // 앞글자에 따른 색상 클래스 결정
      let policyColorClass = "text-muted";
      if (log.policy_id.startsWith("w_")) policyColorClass = "text-blue";
      else if (log.policy_id.startsWith("b_")) policyColorClass = "text-red";

      policyHtml = `
            <a href="javascript:void(0);" 
               onclick="event.stopPropagation(); openPolicyDetail('${log.policy_id}', '${log.matched_type}');" 
               class="badge bg-green-lt ${policyColorClass}">
               ${log.policy_id}
            </a>`;
    } else {
      policyHtml = `
            <span class="badge bg-purple-lt" title="AI 탐지 모델에 의해 식별됨">
                <i class="ti ti-robot me-1"></i> AI ONLY
            </span>`;
    }

    const detailUrl = `/threat_logs/logs/?log_id=${log.log_id}`;

    const row = `
      <tr style="cursor: pointer" onclick="location.href='${detailUrl}'">
        <td><span class="text-muted">${log.log_id}</span></td>
        <td class="text-center">
          <div class="small fw-bold text-nowrap">${log.detected_date}</div>
          <div class="small text-muted">${log.detected_time}</div>
        </td>
        <td class="text-center">
          <span class="text-reset">${log.src_ip}</span>
          <i class="ti ti-arrow-right mx-1 text-muted"></i>
          <span class="fw-bold">${log.dst_ip}</span>
        </td>
        <td class="text-center">
          <span class="badge bg-blue-lt">${log.protocol}</span>
          <span class="text-muted small">:${log.dst_port}</span>
        </td>
        <td style="max-width: 250px">
          <div class="text-truncate fw-bold text-dark w-100 text-center" title="${log.domain}">${log.domain || "-"}</div>
          <div class="text-truncate small text-muted w-100 text-center" title="${log.request_url}">${log.request_url || ""}</div>
        </td>
        <td class="text-center align-middle">
          ${policyHtml}
        </td>
        <td class="text-center">${getMatchedBadge(log.matched_type)}</td>
        <td class="text-center">
          <div class="fw-bold ${aiClass}">${log.ai_score ? Number(log.ai_score).toFixed(2) : "-"}</div>
        </td>
        <td class="text-center">${getActionBadge(log.action_taken)}</td>
      </tr>
    `;
    logContainer.insertAdjacentHTML("beforeend", row);
  });
}

function renderPagination(info) {
  const paginationUl = document.getElementById("log-pagination");
  if (!paginationUl) return;
  paginationUl.innerHTML = "";

  const prevDisabled = !info.has_previous ? "disabled" : "";
  paginationUl.insertAdjacentHTML(
    "beforeend",
    `
    <li class="page-item ${prevDisabled}">
      <a class="page-link" href="javascript:void(0)" onclick="initLogTable(${info.current_page - 1})">
        <i class="ti ti-chevron-left"></i>
      </a>
    </li>
    `,
  );

  info.page_range.forEach((num) => {
    if (num >= info.current_page - 2 && num <= info.current_page + 2) {
      const activeClass = num === info.current_page ? "active" : "";
      paginationUl.insertAdjacentHTML(
        "beforeend",
        `
            <li class="page-item ${activeClass}">
              <a class="page-link" href="javascript:void(0)" onclick="initLogTable(${num})">${num}</a>
            </li>
          `,
      );
    }
  });

  const nextDisabled = !info.has_next ? "disabled" : "";
  paginationUl.insertAdjacentHTML(
    "beforeend",
    `
        <li class="page-item ${nextDisabled}">
            <a class="page-link" href="javascript:void(0)" onclick="initLogTable(${info.current_page + 1})">
                <i class="ti ti-chevron-right"></i>
            </a>
        </li>
    `,
  );
}

function getMatchedBadge(type) {
  if (type === 1) return '<span class="badge bg-green-lt">화이트</span>';
  if (type === 2) return '<span class="badge bg-red-lt">블랙</span>';
  return '<span class="badge bg-purple-lt">AI 분석</span>';
}

function getActionBadge(action) {
  const actionNum = Number(action);

  if (actionNum === 1) return '<span class="badge bg-success-lt">안전</span>';
  if (actionNum === 2) return '<span class="badge bg-warning-lt">경고</span>';
  if (actionNum === 3) return '<span class="badge bg-danger-lt">차단</span>';

  return '<span class="badge bg-secondary-lt">기타</span>';
}

function updateSummaryCards() {
  const apiUrl = "/dashboard/api/summary-stats/";

  fetch(apiUrl)
    .then((response) => {
      if (!response.ok) throw new Error("Network response was not ok");
      return response.json();
    })
    .then((data) => {

      document.getElementById("today-packet-count").innerText =
        data.packets.today_total.toLocaleString();

      document.getElementById('peak-time-text').innerText = 
        data.packets.peak_time;

      const white = data.white;
      document.getElementById("active-whitelist-count").innerText =
        white.active.toLocaleString();
      document.getElementById("total-whitelist-count").innerText =
        white.total.toLocaleString();
      document.getElementById("whitelist-progress-bar").style.width =
        white.percent + "%";

      const black = data.black;
      document.getElementById("active-blacklist-count").innerText =
        black.active.toLocaleString();
      document.getElementById("total-blacklist-count").innerText =
        black.total.toLocaleString();
      document.getElementById("blacklist-progress-bar").style.width =
        black.percent + "%";

      const versionElement = document.getElementById("ai-version-text");
      if (versionElement) versionElement.innerText = data.ai.version;
      const thresholdElement = document.getElementById("ai-threshold-text");
      if (thresholdElement) thresholdElement.innerText = data.ai.threshold;

    })
    .catch((error) => console.error("Error fetching summary:", error));
}

document.addEventListener("DOMContentLoaded", initDashboard);
document.querySelectorAll(".line-btn-group .btn").forEach((button) => {
  button.addEventListener("click", function () {
    document
      .querySelectorAll(".line-btn-group .btn")
      .forEach((btn) => btn.classList.remove("active"));
    this.classList.add("active");

    const period = this.getAttribute("data-period");
    updateLineChart(period);
  });
});
document.querySelectorAll(".trend-btn-group .btn").forEach((button) => {
  button.addEventListener("click", function () {
    document
      .querySelectorAll(".trend-btn-group .btn")
      .forEach((btn) => btn.classList.remove("active"));
    this.classList.add("active");

    const period = this.getAttribute("data-period");
    updateRealTimeTrendChart(period);
  });
});
document.querySelectorAll(".status-btn-group .btn").forEach((button) => {
  button.addEventListener("click", function () {
    document
      .querySelectorAll(".status-btn-group .btn")
      .forEach((btn) => btn.classList.remove("active"));
    this.classList.add("active");

    const period = this.getAttribute("data-period");
    updateStatusByPolicyChart(period);
  });
});
document.querySelectorAll(".ip-btn-group .btn").forEach((button) => {
  button.addEventListener("click", function () {
    document
      .querySelectorAll(".ip-btn-group .btn")
      .forEach((btn) => btn.classList.remove("active"));
    this.classList.add("active");

    const period = this.getAttribute("data-period");
    updateTopIpsData(period);
  });
});
