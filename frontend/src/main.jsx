// @limnixz
import React from "react";
import ReactDOM from "react-dom/client";
import App from "./App";
import { installSmoothScroll } from "./utils/smoothScroll";

installSmoothScroll();

ReactDOM.createRoot(document.getElementById("root")).render(
  <React.StrictMode>
    <App />
  </React.StrictMode>,
);
